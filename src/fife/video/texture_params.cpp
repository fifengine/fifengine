// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "video/texture_params.h"

#include <algorithm>

namespace FIFE
{
    namespace
    {
        uint32_t floorLog2(uint32_t value)
        {
            uint32_t log = 0;
            while (value > 1U) {
                value >>= 1U;
                ++log;
            }
            return log;
        }

        TextureMinFilter minFilterFor(TextureFiltering filtering, bool mipmapping)
        {
            switch (filtering) {
            case TEXTURE_FILTER_NONE:
                return mipmapping ? TextureMinFilter::NearestMipmapNearest : TextureMinFilter::Nearest;
            case TEXTURE_FILTER_BILINEAR:
                return mipmapping ? TextureMinFilter::LinearMipmapNearest : TextureMinFilter::Linear;
            case TEXTURE_FILTER_TRILINEAR:
            case TEXTURE_FILTER_ANISOTROPIC:
                return mipmapping ? TextureMinFilter::LinearMipmapLinear : TextureMinFilter::Linear;
            }
            return mipmapping ? TextureMinFilter::LinearMipmapLinear : TextureMinFilter::Linear;
        }

        TextureMagFilter magFilterFor(TextureFiltering filtering)
        {
            return filtering == TEXTURE_FILTER_NONE ? TextureMagFilter::Nearest : TextureMagFilter::Linear;
        }
    } // namespace

    uint32_t fullMipmapLevelCount(uint32_t width, uint32_t height)
    {
        uint32_t const longest = std::max(width, height);
        return longest == 0U ? 1U : 1U + floorLog2(longest);
    }

    int32_t mipmapLevelCapForGutter(uint32_t gutter)
    {
        return gutter < 2U ? 0 : static_cast<int32_t>(floorLog2(gutter));
    }

    bool isPowerOfTwo(uint32_t value)
    {
        return value != 0U && (value & (value - 1U)) == 0U;
    }

    bool shouldDilateAlpha(TextureFiltering filter, bool mipmapping)
    {
        return filter != TEXTURE_FILTER_NONE || mipmapping;
    }

    TextureParams makeTextureParams(TextureParamsInput const & input)
    {
        TextureParams out;
        out.supportsMaxLevel = input.supportsMaxLevel;

        uint32_t const full     = fullMipmapLevelCount(input.width, input.height);
        uint32_t const levelCap = std::min(input.levelCap, full - 1U);

        if (input.mipmapping) {
            if (input.supportsMaxLevel) {
                out.maxLevel        = levelCap;
                out.generateMipmaps = out.maxLevel > 0U;
            } else if (isPowerOfTwo(input.width) && isPowerOfTwo(input.height) && levelCap == full - 1U) {
                out.maxLevel        = full - 1U;
                out.generateMipmaps = full > 1U;
            }
        }

        out.minFilter = minFilterFor(input.filtering, out.generateMipmaps);
        out.magFilter = magFilterFor(input.filtering);
        out.useAnisotropy =
            input.filtering == TEXTURE_FILTER_ANISOTROPIC && input.anisotropySupported && input.maxAnisotropy > 0U;
        out.maxAnisotropy = out.useAnisotropy ? input.maxAnisotropy : 0U;
        out.dilateAlpha   = shouldDilateAlpha(input.filtering, input.mipmapping);
        return out;
    }
} // namespace FIFE
