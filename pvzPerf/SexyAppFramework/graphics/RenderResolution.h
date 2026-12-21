#pragma once
#include <limits>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <utility>

namespace Sexy {
struct RenderResolution {
    int height = 600;
    static RenderResolution FromPackage();

    std::vector<std::uint32_t> LogicalPixels(std::vector<std::uint32_t> pixels, int width, int rows) const {
        const int scale = height / 600;
        if (scale == 1) return pixels;
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < width; ++x)
                pixels[std::size_t(y) * width + x] = pixels[
                    std::size_t(y * scale + scale / 2) * width * scale + x * scale + scale / 2];
        pixels.resize(std::size_t(width) * rows);
        return pixels;
    }

    // Only for surfaces whose compositor stretches the buffer to the full view.
    constexpr std::pair<int, int> OutputPixels(int width, int rows) const {
        if (width <= 0 || height <= 0 || rows <= height) return {width, rows};
        const auto scaled = (std::int64_t(width) * height + rows / 2) / rows;
        return {scaled > 0 ? int(scaled) : 1, height};
    }

    constexpr std::pair<int, int> ScenePixels(int logicalWidth, int logicalHeight) const {
        const auto pixels = [this](int dimension) {
            const auto extent = (static_cast<long long>(dimension) * height + 300) / 600;
            if (extent > (std::numeric_limits<int>::max)())
                throw std::overflow_error("Scene extent exceeds the renderer's integer range");
            return extent > 0 ? static_cast<int>(extent) : 1;
        };
        return {pixels(logicalWidth), pixels(logicalHeight)};
    }
};
}
