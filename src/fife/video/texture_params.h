// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_VIDEO_TEXTURE_PARAMS_H
#define FIFE_VIDEO_TEXTURE_PARAMS_H

#include <cstdint>
#include <limits>

#include "platform.h"

namespace FIFE
{
    /** Texture filtering modes requested through the render backend. */
    enum TextureFiltering : uint8_t
    {
        TEXTURE_FILTER_NONE        = 0,
        TEXTURE_FILTER_BILINEAR    = 1,
        TEXTURE_FILTER_TRILINEAR   = 2,
        TEXTURE_FILTER_ANISOTROPIC = 3
    };

    /** Backend-neutral minification filter. */
    enum class TextureMinFilter : uint8_t
    {
        Nearest,
        Linear,
        NearestMipmapNearest,
        LinearMipmapNearest,
        LinearMipmapLinear
    };

    /** Backend-neutral magnification filter. */
    enum class TextureMagFilter : uint8_t
    {
        Nearest,
        Linear
    };

    /** Inputs for the texture parameter policy. */
    struct TextureParamsInput
    {
            TextureFiltering filtering{TEXTURE_FILTER_NONE};
            bool mipmapping{false};
            uint32_t width{0};
            uint32_t height{0};
            /** Maximum mip level (0 means only level 0). */
            uint32_t levelCap{std::numeric_limits<uint32_t>::max()};
            bool anisotropySupported{false};
            uint32_t maxAnisotropy{0};
            bool supportsMaxLevel{false};
    };

    /** Resolved texture parameters for an upload path. */
    struct TextureParams
    {
            TextureMinFilter minFilter{TextureMinFilter::Nearest};
            TextureMagFilter magFilter{TextureMagFilter::Nearest};
            bool useAnisotropy{false};
            uint32_t maxAnisotropy{0};
            /** Maximum mip level, not a level count. */
            uint32_t maxLevel{0};
            bool generateMipmaps{false};
            bool dilateAlpha{false};
            bool supportsMaxLevel{false};
    };

    /** Resolves the texture filtering, mipmapping and anisotropy policy. */
    FIFE_API TextureParams makeTextureParams(TextureParamsInput const & input);

    /** Returns the number of mip levels including level 0 for the longest side. */
    FIFE_API uint32_t fullMipmapLevelCount(uint32_t width, uint32_t height);

    /** Returns the highest mip level that still fits a gutter of the given size. */
    FIFE_API int32_t mipmapLevelCapForGutter(uint32_t gutter);

    /** Returns true when value is a non-zero power of two. */
    FIFE_API bool isPowerOfTwo(uint32_t value);

    /** Returns true when filtering or mipmapping needs dilated alpha. */
    FIFE_API bool shouldDilateAlpha(TextureFiltering filter, bool mipmapping);
} // namespace FIFE

#endif // FIFE_VIDEO_TEXTURE_PARAMS_H
