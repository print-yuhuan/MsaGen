/* Modified by MsaGen for Windows desktop integration. */
#include "core/render/image_source.h"

#include "3rd/stb_image.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4244)
#endif
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "3rd/nanosvg.h"
#include "3rd/nanosvgrast.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <unordered_map>

namespace core::render::image {
namespace {

std::unordered_map<std::string, std::weak_ptr<const StaticImageData>> gStaticImageCache;
std::unordered_map<std::string, std::weak_ptr<const GifFrameData>> gGifCache;
struct RetainedStaticImage {
    std::shared_ptr<const StaticImageData> image;
    std::uint64_t lastUse = 0;
};

std::unordered_map<std::string, RetainedStaticImage> gRetainedStaticImageCache;
std::size_t gRetainedStaticImageBytes = 0;
std::uint64_t gStaticImageUseSerial = 0;
constexpr std::size_t kMaxWeakImageCacheEntries = 512;
constexpr std::size_t kMaxRetainedStaticImageEntries = 64;
constexpr std::size_t kMaxRetainedStaticImageBytes = 64u * 1024u * 1024u;

template <typename Cache>
void pruneWeakCache(Cache& cache) {
    if (cache.size() <= kMaxWeakImageCacheEntries) {
        return;
    }
    for (auto it = cache.begin(); it != cache.end();) {
        if (it->second.expired()) {
            it = cache.erase(it);
        } else {
            ++it;
        }
    }
    while (cache.size() > kMaxWeakImageCacheEntries) {
        cache.erase(cache.begin());
    }
}

void retainStaticImage(const std::string& cacheKey,
                       const std::shared_ptr<const StaticImageData>& image) {
    if (cacheKey.empty() || !image) {
        return;
    }

    const auto existing = gRetainedStaticImageCache.find(cacheKey);
    if (existing != gRetainedStaticImageCache.end()) {
        gRetainedStaticImageBytes -= existing->second.image->byteCount;
    }
    gRetainedStaticImageCache[cacheKey] = {image, ++gStaticImageUseSerial};
    gRetainedStaticImageBytes += image->byteCount;

    while (gRetainedStaticImageCache.size() > kMaxRetainedStaticImageEntries ||
           gRetainedStaticImageBytes > kMaxRetainedStaticImageBytes) {
        auto oldest = gRetainedStaticImageCache.end();
        for (auto it = gRetainedStaticImageCache.begin(); it != gRetainedStaticImageCache.end(); ++it) {
            if (oldest == gRetainedStaticImageCache.end() || it->second.lastUse < oldest->second.lastUse) {
                oldest = it;
            }
        }
        if (oldest == gRetainedStaticImageCache.end()) {
            break;
        }
        gRetainedStaticImageBytes -= oldest->second.image->byteCount;
        gRetainedStaticImageCache.erase(oldest);
    }
}

std::shared_ptr<const StaticImageData> cachedStaticImage(const std::string& cacheKey) {
    const auto cached = gStaticImageCache.find(cacheKey);
    if (cached == gStaticImageCache.end()) {
        return {};
    }
    if (auto image = cached->second.lock()) {
        retainStaticImage(cacheKey, image);
        return image;
    }
    gStaticImageCache.erase(cached);
    return {};
}

void cacheStaticImage(const std::string& cacheKey,
                      const std::shared_ptr<const StaticImageData>& image) {
    if (cacheKey.empty() || !image) {
        return;
    }
    gStaticImageCache[cacheKey] = image;
    retainStaticImage(cacheKey, image);
    pruneWeakCache(gStaticImageCache);
}

std::string lowerCopy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool hasSvgExtension(const std::string& path) {
    return lowerCopy(std::filesystem::u8path(path).extension().u8string()) == ".svg";
}

bool hasGifExtension(const std::string& path) {
    return lowerCopy(std::filesystem::u8path(path).extension().u8string()) == ".gif";
}

bool looksLikeSvgFile(const std::string& path) {
    std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
    if (!input.good()) {
        return false;
    }

    char buffer[512] = {};
    input.read(buffer, sizeof(buffer) - 1);
    std::string head(buffer, static_cast<std::size_t>(input.gcount()));
    head = lowerCopy(head);
    const std::size_t first = head.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return false;
    }
    head = head.substr(first);
    return head.rfind("<svg", 0) == 0 || head.find("<svg") != std::string::npos;
}

bool looksLikeGifFile(const std::string& path) {
    std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
    if (!input.good()) {
        return false;
    }
    char buffer[6] = {};
    input.read(buffer, sizeof(buffer));
    if (input.gcount() != static_cast<std::streamsize>(sizeof(buffer))) {
        return false;
    }
    return std::string(buffer, sizeof(buffer)) == "GIF87a" || std::string(buffer, sizeof(buffer)) == "GIF89a";
}

std::filesystem::path executableDirectory() {
#ifdef _WIN32
    std::vector<char> buffer(MAX_PATH);
    DWORD length = 0;
    while (true) {
        length = GetModuleFileNameA(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size() - 1) {
            break;
        }
        buffer.resize(buffer.size() * 2);
    }
    return std::filesystem::path(buffer.data()).parent_path();
#elif defined(__APPLE__)
    std::vector<char> buffer(4096);
    uint32_t size = static_cast<uint32_t>(buffer.size());
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
        buffer.resize(size);
        if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
            return {};
        }
    }
    std::error_code error;
    return std::filesystem::absolute(std::filesystem::path(buffer.data()), error).parent_path();
#elif defined(__linux__)
    std::vector<char> buffer(4096);
    const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (length <= 0) {
        return {};
    }
    buffer[static_cast<std::size_t>(length)] = '\0';
    std::error_code error;
    return std::filesystem::absolute(std::filesystem::path(buffer.data()), error).parent_path();
#else
    return {};
#endif
}

void flipRgbaRows(std::vector<unsigned char>& pixels, int width, int height) {
    if (width <= 0 || height <= 1 || pixels.empty()) {
        return;
    }
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 4u;
    std::vector<unsigned char> temp(rowBytes);
    for (int y = 0; y < height / 2; ++y) {
        unsigned char* top = pixels.data() + static_cast<std::size_t>(y) * rowBytes;
        unsigned char* bottom = pixels.data() + static_cast<std::size_t>(height - 1 - y) * rowBytes;
        std::copy_n(top, rowBytes, temp.data());
        std::copy_n(bottom, rowBytes, top);
        std::copy_n(temp.data(), rowBytes, bottom);
    }
}

bool rasterizeSvgString(const std::string& svg,
                        int targetWidth,
                        int targetHeight,
                        bool flipVertically,
                        std::vector<unsigned char>& pixels,
                        int& width,
                        int& height) {
    pixels.clear();
    width = 0;
    height = 0;

    if (svg.empty()) {
        return false;
    }

    std::vector<char> svgBuffer(svg.begin(), svg.end());
    svgBuffer.push_back('\0');
    NSVGimage* svgImage = nsvgParse(svgBuffer.data(), "px", 96.0f);
    if (svgImage == nullptr || svgImage->width <= 0.0f || svgImage->height <= 0.0f) {
        if (svgImage != nullptr) {
            nsvgDelete(svgImage);
        }
        return false;
    }

    const float scaleX = static_cast<float>(targetWidth) / svgImage->width;
    const float scaleY = static_cast<float>(targetHeight) / svgImage->height;
    const float scale = std::max(0.0001f, std::min(scaleX, scaleY));
    const float rasterWidth = svgImage->width * scale;
    const float rasterHeight = svgImage->height * scale;
    const float offsetX = (static_cast<float>(targetWidth) - rasterWidth) * 0.5f;
    const float offsetY = (static_cast<float>(targetHeight) - rasterHeight) * 0.5f;

    width = targetWidth;
    height = targetHeight;
    pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u, 0);

    NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
    if (rasterizer == nullptr) {
        nsvgDelete(svgImage);
        pixels.clear();
        width = 0;
        height = 0;
        return false;
    }

    nsvgRasterize(rasterizer, svgImage, offsetX, offsetY, scale, pixels.data(), width, height, width * 4);
    nsvgDeleteRasterizer(rasterizer);
    nsvgDelete(svgImage);

    if (flipVertically) {
        flipRgbaRows(pixels, width, height);
    }
    return !pixels.empty();
}

bool rasterizeSvgFile(const std::string& path,
                      int targetWidth,
                      int targetHeight,
                      bool flipVertically,
                      std::vector<unsigned char>& pixels,
                      int& width,
                      int& height) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.good()) {
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return rasterizeSvgString(buffer.str(), targetWidth, targetHeight, flipVertically, pixels, width, height);
}

bool readBinaryFile(const std::string& path, std::vector<unsigned char>& bytes) {
    bytes.clear();
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file.good()) {
        return false;
    }
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size <= 0) {
        return false;
    }
    file.seekg(0, std::ios::beg);
    bytes.resize(static_cast<std::size_t>(size));
    file.read(reinterpret_cast<char*>(bytes.data()), size);
    if (!file.good() && !file.eof()) {
        bytes.clear();
        return false;
    }
    return true;
}

std::string baseImageCacheKey(const std::string& resolvedPath, bool flipVertically) {
    return resolvedPath + (flipVertically ? "#flip" : "#noflip");
}

std::string imageFileVersionSuffix(const std::string& resolvedPath) {
    std::error_code error;
    const std::filesystem::path nativePath = std::filesystem::u8path(resolvedPath);
    const std::filesystem::file_time_type modified =
        std::filesystem::last_write_time(nativePath, error);
    if (error) {
        return {};
    }

    const auto size = std::filesystem::file_size(nativePath, error);
    if (error) {
        return {};
    }

    const auto modifiedTicks = static_cast<long long>(modified.time_since_epoch().count());
    return "#size=" + std::to_string(size) +
           "#mtime=" + std::to_string(modifiedTicks);
}

std::shared_ptr<const StaticImageData> decodeStaticImageFromPath(const std::string& resolvedPath,
                                                                 bool flipVertically) {
    int width = 0;
    int height = 0;
    int channels = 0;
    std::vector<unsigned char> svgPixels;
    unsigned char* pixels = nullptr;

    if (hasSvgExtension(resolvedPath) || looksLikeSvgFile(resolvedPath)) {
        constexpr int kSvgRasterSize = 512;
        if (!rasterizeSvgFile(resolvedPath, kSvgRasterSize, kSvgRasterSize,
                              flipVertically, svgPixels, width, height)) {
            return {};
        }
        pixels = svgPixels.data();
    } else {
        stbi_set_flip_vertically_on_load_thread(flipVertically ? 1 : 0);
#ifdef _WIN32
        FILE* file = nullptr;
        const std::filesystem::path nativePath = std::filesystem::u8path(resolvedPath);
        if (_wfopen_s(&file, nativePath.c_str(), L"rb") == 0 && file != nullptr) {
            pixels = stbi_load_from_file(file, &width, &height, &channels, STBI_rgb_alpha);
            std::fclose(file);
        }
#else
        pixels = stbi_load(resolvedPath.c_str(), &width, &height, &channels, STBI_rgb_alpha);
#endif
        if (pixels == nullptr || width <= 0 || height <= 0) {
            if (pixels != nullptr) {
                stbi_image_free(pixels);
            }
            return {};
        }
    }

    auto image = std::make_shared<StaticImageData>();
    image->width = width;
    image->height = height;
    image->byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    if (svgPixels.empty()) {
        image->pixels = std::shared_ptr<unsigned char>(pixels, [](unsigned char* data) {
            stbi_image_free(data);
        });
    } else {
        auto owner = std::make_shared<std::vector<unsigned char>>(std::move(svgPixels));
        image->pixels = std::shared_ptr<unsigned char>(owner, owner->data());
    }
    return image;
}
} // namespace

std::string imageCacheKey(const std::string& resolvedPath, bool flipVertically) {
    return baseImageCacheKey(resolvedPath, flipVertically) + imageFileVersionSuffix(resolvedPath);
}

std::string resolveImagePath(const std::string& source) {
    if (source.empty()) return {};
    auto file = std::filesystem::u8path(source);
    if (file.is_relative()) file = executableDirectory() / file;
    std::error_code error;
    return std::filesystem::is_regular_file(file, error) ? file.u8string() : std::string{};
}

bool isGifPath(const std::string& path) {
    return hasGifExtension(path) || looksLikeGifFile(path);
}

std::shared_ptr<const StaticImageData> loadStaticImageFromPath(const std::string& resolvedPath,
                                                               bool flipVertically) {
    if (resolvedPath.empty()) {
        return {};
    }

    const std::string cacheKey = imageCacheKey(resolvedPath, flipVertically);
    if (auto image = cachedStaticImage(cacheKey)) {
        return image;
    }

    auto image = decodeStaticImageFromPath(resolvedPath, flipVertically);
    if (image) {
        cacheStaticImage(cacheKey, image);
    }
    return image;
}

std::shared_ptr<const StaticImageData> loadStaticSvg(const std::string& cacheKey,
                                                     const std::string& svg,
                                                     bool flipVertically) {
    if (cacheKey.empty() || svg.empty()) {
        return {};
    }

    const std::string resolvedCacheKey = "svg-string:" + cacheKey + "#" +
                                         std::to_string(std::hash<std::string>{}(svg)) +
                                         (flipVertically ? "#flip" : "#noflip");
    if (auto image = cachedStaticImage(resolvedCacheKey)) {
        return image;
    }

    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels;
    constexpr int kSvgRasterSize = 512;
    if (!rasterizeSvgString(svg, kSvgRasterSize, kSvgRasterSize, flipVertically, pixels, width, height)) {
        return {};
    }

    auto image = std::make_shared<StaticImageData>();
    image->width = width;
    image->height = height;
    image->byteCount = pixels.size();
    auto owner = std::make_shared<std::vector<unsigned char>>(std::move(pixels));
    image->pixels = std::shared_ptr<unsigned char>(owner, owner->data());
    cacheStaticImage(resolvedCacheKey, image);
    return image;
}

std::shared_ptr<const GifFrameData> loadGifFrames(const std::string& resolvedPath,
                                                  bool flipVertically) {
    if (resolvedPath.empty()) {
        return {};
    }

    const std::string cacheKey = imageCacheKey(resolvedPath, flipVertically);
    const auto cached = gGifCache.find(cacheKey);
    if (cached != gGifCache.end()) {
        if (auto frames = cached->second.lock()) {
            return frames;
        }
        gGifCache.erase(cached);
    }

    std::vector<unsigned char> bytes;
    if (!readBinaryFile(resolvedPath, bytes)) {
        return {};
    }

    stbi_set_flip_vertically_on_load_thread(flipVertically ? 1 : 0);
    int* delays = nullptr;
    int width = 0;
    int height = 0;
    int frames = 0;
    int channels = 0;
    unsigned char* pixels = stbi_load_gif_from_memory(bytes.data(),
                                                      static_cast<int>(bytes.size()),
                                                      &delays,
                                                      &width,
                                                      &height,
                                                      &frames,
                                                      &channels,
                                                      STBI_rgb_alpha);
    if (pixels == nullptr || width <= 0 || height <= 0 || frames <= 0) {
        if (pixels != nullptr) {
            stbi_image_free(pixels);
        }
        if (delays != nullptr) {
            stbi_image_free(delays);
        }
        return {};
    }

    auto data = std::make_shared<GifFrameData>();
    const std::size_t frameBytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    data->pixels.assign(pixels, pixels + frameBytes * static_cast<std::size_t>(frames));
    data->delays.assign(static_cast<std::size_t>(frames), 100);
    for (int i = 0; i < frames; ++i) {
        data->delays[static_cast<std::size_t>(i)] = std::max(10, delays != nullptr ? delays[i] : 100);
    }
    data->width = width;
    data->height = height;
    data->frameCount = frames;
    stbi_image_free(pixels);
    if (delays != nullptr) {
        stbi_image_free(delays);
    }
    gGifCache[cacheKey] = data;
    pruneWeakCache(gGifCache);
    return data;
}

} // namespace core::render::image
