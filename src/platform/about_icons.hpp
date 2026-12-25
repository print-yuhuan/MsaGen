#pragma once

#include "eui/dsl.h"
#include "eui/image.h"
#include "3rd/nanosvg.h"
#include "3rd/nanosvgrast.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace platform::icons {
namespace detail {
using Pixels = std::vector<unsigned char>;
using Image = std::shared_ptr<const eui::GpuImage>;

// EUI renders inline SVG into a 512px texture. GL_LINEAR samples only four
// texels, missing most of the stroke coverage when shrinking that to 18–30px.
// Use the same bundled NanoSVG parser, then integrate each device pixel's area.
inline Pixels rasterize(std::string svg, int side) {
    std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> shape(
        nsvgParse(svg.data(), "px", 96), nsvgDelete);
    if (!shape || shape->width <= 0 || shape->height <= 0)
        return {};
    std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> raster(
        nsvgCreateRasterizer(), nsvgDeleteRasterizer);
    if (!raster)
        return {};
    const int factor = std::clamp(1024 / side, 1, 8), samples = factor * factor;
    const int width = side * factor;
    const float scale = float(width) / std::max(shape->width, shape->height);
    Pixels source(width * width * 4);
    nsvgRasterize(raster.get(), shape.get(), (width - scale * shape->width) / 2,
                  (width - scale * shape->height) / 2, scale, source.data(), width, width, width * 4);

    // NanoSVG and EUI both use straight alpha. Average premultiplied channels
    // and undo the multiplication only once, including at white/teal edges.
    Pixels result(side * side * 4);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            int alpha = 0, rgb[3]{};
            for (int dy = 0; dy < factor; ++dy) {
                const auto *p = source.data() + 4 * ((y * factor + dy) * width + x * factor);
                for (int dx = 0; dx < factor; ++dx, p += 4) {
                    alpha += p[3];
                    for (int c = 0; c < 3; ++c)
                        rgb[c] += p[c] * p[3];
                }
            }
            auto *pixel = result.data() + 4 * (y * side + x);
            pixel[3] = static_cast<unsigned char>((alpha + samples / 2) / samples);
            if (alpha)
                for (int c = 0; c < 3; ++c)
                    pixel[c] = static_cast<unsigned char>((rgb[c] + alpha / 2) / alpha);
        }

    // Fractional DPI origins mix adjacent texels. Extend edge RGB by one
    // transparent texel so bilinear sampling cannot introduce a dark halo.
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            auto *pixel = result.data() + 4 * (y * side + x);
            if (pixel[3])
                continue;
            const auto *edge = pixel;
            for (int j = std::max(0, y - 1); j <= std::min(side - 1, y + 1); ++j)
                for (int i = std::max(0, x - 1); i <= std::min(side - 1, x + 1); ++i) {
                    const auto *other = result.data() + 4 * (j * side + i);
                    if (other[3] > edge[3])
                        edge = other;
                }
            if (edge != pixel)
                std::copy_n(edge, 3, pixel);
        }
    return result;
}

struct Texture {
    GLFWwindow *context = glfwGetCurrentContext();
    GLuint name = 0;
    ~Texture() {
        if (name && context == glfwGetCurrentContext())
            glDeleteTextures(1, &name);
    }
};

inline Image upload(const eui::GpuDeviceInfo &device, const Pixels &pixels, int side) {
    if (pixels.empty())
        return {};
    auto texture = std::make_shared<Texture>();
    glGenTextures(1, &texture->name);
    if (!texture->name)
        return {};
    GLint bound = 0, buffer = 0, alignment = 0, length = 0, rows = 0, columns = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &length);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS, &rows);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &columns);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glBindTexture(GL_TEXTURE_2D, texture->name);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bound));
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, columns);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, rows);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, length);
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(buffer));
    return eui::image::importGpuImage({device, side, side, texture->name}, texture);
}

struct Entry {
    std::string svg;
    float size;
    Image image;
};
// Measurement passes use temporary Ui objects. Share the immutable textures
// with the real pass, retaining just the current DPI for each icon and size.
inline thread_local std::vector<Entry> cache;
inline Image lookup(const std::string &svg, float size, float pixelScale) {
    const auto device = eui::image::gpuDevice();
    if (device.api != eui::GpuApi::OpenGL || !glfwGetCurrentContext())
        return {};
    // Rasterize at the window's current pixel density, including fractional DPI scales.
    const int side = std::clamp(int(std::lround(size * pixelScale)), 1, 1536);
    for (auto &entry : cache)
        if (entry.size == size && entry.svg == svg) {
            const auto &d = entry.image->descriptor();
            if (d.device.identity == device.identity && d.width == side)
                return entry.image;
            auto next = upload(device, rasterize(svg, side), side);
            if (next)
                entry.image = next;
            return next;
        }
    auto image = upload(device, rasterize(svg, side), side);
    if (image) {
        if (cache.size() >= 64)
            cache.erase(cache.begin());
        cache.push_back({svg, size, image});
    }
    return image;
}
} // namespace detail

inline void clear() { detail::cache.clear(); }

inline void draw(eui::Ui &u, const std::string &id, const std::string &svg, float x, float y,
                 float size, float pixelScale, eui::Color tint = eui::Color("#FFFFFF"),
                 bool positioned = true) {
    const auto paint = [&](auto &node) {
        if (positioned)
            node.position(x, y);
        node.size(size, size).pixelAligned().tint(tint).stretch().build();
    };
    if (auto image = detail::lookup(svg, size, pixelScale))
        paint(u.image(id).texture(image));
    else
        paint(u.svg(id).source(svg));
}

inline void draw(eui::Ui &u, const std::string &id, const std::string &svg, float size,
                 float pixelScale, eui::Color tint = eui::Color("#FFFFFF")) {
    draw(u, id, svg, 0, 0, size, pixelScale, tint, false);
}
} // namespace platform::icons
