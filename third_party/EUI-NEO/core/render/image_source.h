/* Modified by MsaGen for Windows desktop integration. */
#pragma once

#include "core/render/render_types.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace core::render::image {

struct StaticImageData {
    std::shared_ptr<unsigned char> pixels;
    std::size_t byteCount = 0;
    int width = 0;
    int height = 0;
};

struct GifFrameData {
    std::vector<unsigned char> pixels;
    std::vector<int> delays;
    int width = 0;
    int height = 0;
    int frameCount = 0;
};

std::string imageCacheKey(const std::string& resolvedPath, bool flipVertically);
std::string resolveImagePath(const std::string& source);
bool isGifPath(const std::string& path);

std::shared_ptr<const StaticImageData> loadStaticImageFromPath(const std::string& resolvedPath,
                                                               bool flipVertically);
std::shared_ptr<const StaticImageData> loadStaticSvg(const std::string& cacheKey,
                                                     const std::string& svg,
                                                     bool flipVertically);
std::shared_ptr<const GifFrameData> loadGifFrames(const std::string& resolvedPath,
                                                  bool flipVertically);

} // namespace core::render::image
