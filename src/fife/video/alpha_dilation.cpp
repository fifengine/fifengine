// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "video/alpha_dilation.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace FIFE
{
    void dilateAlphaEdges(uint8_t* rgba, uint32_t width, uint32_t height, uint32_t pitch)
    {
        if (rgba == nullptr || width == 0 || height == 0) {
            return;
        }

        std::size_t const pixelCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        std::vector<uint8_t> visited(pixelCount, 0);
        std::vector<std::pair<uint32_t, uint32_t>> queue;
        queue.reserve(pixelCount);

        auto pixelAt = [rgba, pitch](uint32_t x, uint32_t y) -> uint8_t* {
            return rgba + static_cast<std::size_t>(y) * static_cast<std::size_t>(pitch) +
                   static_cast<std::size_t>(x) * 4U;
        };
        auto indexOf = [width](uint32_t x, uint32_t y) -> std::size_t {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
        };

        // Multi-source BFS: every pixel with alpha > 0 is a seed.
        for (uint32_t y = 0; y < height; ++y) {
            for (uint32_t x = 0; x < width; ++x) {
                if (pixelAt(x, y)[3] != 0U) {
                    visited[indexOf(x, y)] = 1;
                    queue.emplace_back(x, y);
                }
            }
        }

        std::size_t head = 0;
        while (head < queue.size()) {
            auto const [x, y] = queue[head];
            ++head;

            uint8_t const * const source = pixelAt(x, y);
            auto expand                  = [&](uint32_t nx, uint32_t ny) {
                if (nx >= width || ny >= height) {
                    return;
                }
                std::size_t const index = indexOf(nx, ny);
                if (visited[index] != 0U) {
                    return;
                }
                uint8_t* const target = pixelAt(nx, ny);
                if (target[3] != 0U) {
                    return;
                }
                target[0]      = source[0];
                target[1]      = source[1];
                target[2]      = source[2];
                visited[index] = 1;
                queue.emplace_back(nx, ny);
            };

            // Fixed order keeps the result deterministic: left, right, up, down.
            if (x > 0U) {
                expand(x - 1U, y);
            }
            if (x + 1U < width) {
                expand(x + 1U, y);
            }
            if (y > 0U) {
                expand(x, y - 1U);
            }
            if (y + 1U < height) {
                expand(x, y + 1U);
            }
        }
    }
} // namespace FIFE
