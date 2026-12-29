// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "video/atlas_tile.h"

// Standard C++ library includes
#include <cstring>
#include <span>

namespace FIFE
{
    SDL_Surface* buildPaddedAtlasTile(SDL_Surface* source, uint32_t gutter)
    {
        if (source == nullptr) {
            return nullptr;
        }

        uint32_t const contentWidth  = static_cast<uint32_t>(source->w);
        uint32_t const contentHeight = static_cast<uint32_t>(source->h);
        int32_t const paddedWidth    = source->w + static_cast<int32_t>(2 * gutter);
        int32_t const paddedHeight   = source->h + static_cast<int32_t>(2 * gutter);

        SDL_Surface* tile = SDL_CreateSurface(paddedWidth, paddedHeight, SDL_PIXELFORMAT_RGBA32);
        if (tile == nullptr) {
            return nullptr;
        }
        if (!SDL_FillSurfaceRect(tile, nullptr, 0)) {
            SDL_DestroySurface(tile);
            return nullptr;
        }

        SDL_BlendMode previousBlendMode = SDL_BLENDMODE_NONE;
        SDL_GetSurfaceBlendMode(source, &previousBlendMode);
        SDL_SetSurfaceBlendMode(source, SDL_BLENDMODE_NONE);
        SDL_Rect const dstrect{
            .x = static_cast<int>(gutter), .y = static_cast<int>(gutter), .w = source->w, .h = source->h};
        bool const blitted = SDL_BlitSurface(source, nullptr, tile, &dstrect);
        SDL_SetSurfaceBlendMode(source, previousBlendMode);
        if (!blitted) {
            SDL_DestroySurface(tile);
            return nullptr;
        }

        auto* const rawPixels = static_cast<uint32_t*>(tile->pixels);
        size_t const stride   = static_cast<size_t>(tile->pitch) / sizeof(uint32_t);
        auto const pixels     = std::span<uint32_t>(rawPixels, stride * static_cast<size_t>(paddedHeight));

        if (contentWidth == 0 || contentHeight == 0) {
            return tile;
        }

        // Extrude the left and right columns of every content row.
        for (uint32_t y = gutter; y < gutter + contentHeight; ++y) {
            auto row                  = pixels.subspan(static_cast<size_t>(y) * stride, stride);
            uint32_t const leftPixel  = row[gutter];
            uint32_t const rightPixel = row[gutter + contentWidth - 1];
            for (uint32_t x = 0; x < gutter; ++x) {
                row[x]                         = leftPixel;
                row[gutter + contentWidth + x] = rightPixel;
            }
        }

        // Extrude the top and bottom rows across the full padded width so the
        // corners inherit the horizontally extruded colours.
        size_t const rowBytes = static_cast<size_t>(paddedWidth) * sizeof(uint32_t);
        for (uint32_t y = 0; y < gutter; ++y) {
            std::memcpy(
                pixels.subspan(static_cast<size_t>(y) * stride).data(),
                pixels.subspan(static_cast<size_t>(gutter) * stride).data(),
                rowBytes);
            std::memcpy(
                pixels.subspan((static_cast<size_t>(gutter + contentHeight + y)) * stride).data(),
                pixels.subspan((static_cast<size_t>(gutter + contentHeight - 1)) * stride).data(),
                rowBytes);
        }

        return tile;
    }
} // namespace FIFE
