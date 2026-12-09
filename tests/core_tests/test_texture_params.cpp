// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <cstdint>
#include <limits>

#include "video/texture_params.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace
{
    FIFE::TextureParams params(FIFE::TextureFiltering filter, bool mip)
    {
        FIFE::TextureParamsInput in;
        in.filtering  = filter;
        in.mipmapping = mip;
        in.width      = 64;
        in.height     = 64;
        return FIFE::makeTextureParams(in);
    }
} // namespace

TEST_CASE("Filter mapping preserves legacy behavior", "[texture][policy]")
{
    using FIFE::TEXTURE_FILTER_ANISOTROPIC;
    using FIFE::TEXTURE_FILTER_BILINEAR;
    using FIFE::TEXTURE_FILTER_NONE;
    using FIFE::TEXTURE_FILTER_TRILINEAR;
    using FIFE::TextureMagFilter;
    using FIFE::TextureMinFilter;

    CHECK(params(TEXTURE_FILTER_NONE, false).minFilter == TextureMinFilter::Nearest);
    CHECK(params(TEXTURE_FILTER_NONE, false).magFilter == TextureMagFilter::Nearest);
    CHECK(params(TEXTURE_FILTER_NONE, true).minFilter == TextureMinFilter::NearestMipmapNearest);
    CHECK(params(TEXTURE_FILTER_NONE, true).magFilter == TextureMagFilter::Nearest);

    CHECK(params(TEXTURE_FILTER_BILINEAR, false).minFilter == TextureMinFilter::Linear);
    CHECK(params(TEXTURE_FILTER_BILINEAR, false).magFilter == TextureMagFilter::Linear);
    CHECK(params(TEXTURE_FILTER_BILINEAR, true).minFilter == TextureMinFilter::LinearMipmapNearest);

    CHECK(params(TEXTURE_FILTER_TRILINEAR, false).minFilter == TextureMinFilter::Linear);
    CHECK(params(TEXTURE_FILTER_TRILINEAR, true).minFilter == TextureMinFilter::LinearMipmapLinear);

    CHECK(params(TEXTURE_FILTER_ANISOTROPIC, false).minFilter == TextureMinFilter::Linear);
    CHECK(params(TEXTURE_FILTER_ANISOTROPIC, false).useAnisotropy == false);
    CHECK(params(TEXTURE_FILTER_ANISOTROPIC, true).minFilter == TextureMinFilter::LinearMipmapLinear);
}

TEST_CASE("Anisotropy is used only when supported and positive", "[texture][policy]")
{
    FIFE::TextureParamsInput in;
    in.filtering           = FIFE::TEXTURE_FILTER_ANISOTROPIC;
    in.mipmapping          = true;
    in.width               = 64;
    in.height              = 64;
    in.anisotropySupported = true;
    in.maxAnisotropy       = 16;

    auto enabled = FIFE::makeTextureParams(in);
    CHECK(enabled.useAnisotropy);
    CHECK(enabled.maxAnisotropy == 16);

    in.maxAnisotropy = 0;
    auto zero        = FIFE::makeTextureParams(in);
    CHECK_FALSE(zero.useAnisotropy);
    CHECK(zero.minFilter == FIFE::TextureMinFilter::LinearMipmapLinear);

    in.anisotropySupported = false;
    in.maxAnisotropy       = 16;
    CHECK_FALSE(FIFE::makeTextureParams(in).useAnisotropy);
}

TEST_CASE("Mip level counts and gutter caps are explicit", "[texture][policy]")
{
    CHECK(FIFE::fullMipmapLevelCount(1, 1) == 1);
    CHECK(FIFE::fullMipmapLevelCount(64, 64) == 7);
    CHECK(FIFE::fullMipmapLevelCount(64, 8) == 7);
    CHECK(FIFE::mipmapLevelCapForGutter(0) == 0);
    CHECK(FIFE::mipmapLevelCapForGutter(1) == 0);
    CHECK(FIFE::mipmapLevelCapForGutter(2) == 1);
    CHECK(FIFE::mipmapLevelCapForGutter(4) == 2);
    CHECK(FIFE::mipmapLevelCapForGutter(8) == 3);
    CHECK(FIFE::isPowerOfTwo(64));
    CHECK_FALSE(FIFE::isPowerOfTwo(48));
}

TEST_CASE("Desktop level caps truncate the chain", "[texture][policy]")
{
    FIFE::TextureParamsInput in;
    in.filtering        = FIFE::TEXTURE_FILTER_TRILINEAR;
    in.mipmapping       = true;
    in.width            = 64;
    in.height           = 64;
    in.levelCap         = 2;
    in.supportsMaxLevel = true;

    auto capped = FIFE::makeTextureParams(in);
    CHECK(capped.generateMipmaps);
    CHECK(capped.maxLevel == 2);
    CHECK(capped.minFilter == FIFE::TextureMinFilter::LinearMipmapLinear);

    in.levelCap = 0;
    auto base   = FIFE::makeTextureParams(in);
    CHECK_FALSE(base.generateMipmaps);
    CHECK(base.maxLevel == 0);
    CHECK(base.minFilter == FIFE::TextureMinFilter::Linear);
}

TEST_CASE("GLES2 has no core level clamp", "[texture][policy]")
{
    FIFE::TextureParamsInput in;
    in.filtering        = FIFE::TEXTURE_FILTER_BILINEAR;
    in.mipmapping       = true;
    in.supportsMaxLevel = false;

    in.width  = 48; // NPOT
    in.height = 48;
    auto npot = FIFE::makeTextureParams(in);
    CHECK_FALSE(npot.generateMipmaps);
    CHECK(npot.maxLevel == 0);
    CHECK(npot.minFilter == FIFE::TextureMinFilter::Linear);

    in.width    = 64; // POT, full chain
    in.height   = 64;
    in.levelCap = std::numeric_limits<uint32_t>::max();
    auto pot    = FIFE::makeTextureParams(in);
    CHECK(pot.generateMipmaps);
    CHECK(pot.maxLevel == 6);
    CHECK(pot.minFilter == FIFE::TextureMinFilter::LinearMipmapNearest);

    in.levelCap = 2; // capped atlas page
    auto capped = FIFE::makeTextureParams(in);
    CHECK_FALSE(capped.generateMipmaps);
    CHECK(capped.maxLevel == 0);
    CHECK(capped.minFilter == FIFE::TextureMinFilter::Linear);
}

TEST_CASE("Dilation is gated on filtering or mipmapping", "[texture][policy]")
{
    CHECK_FALSE(FIFE::shouldDilateAlpha(FIFE::TEXTURE_FILTER_NONE, false));
    CHECK(FIFE::shouldDilateAlpha(FIFE::TEXTURE_FILTER_NONE, true));
    CHECK(FIFE::shouldDilateAlpha(FIFE::TEXTURE_FILTER_BILINEAR, false));
    CHECK(FIFE::shouldDilateAlpha(FIFE::TEXTURE_FILTER_TRILINEAR, false));
    CHECK(FIFE::shouldDilateAlpha(FIFE::TEXTURE_FILTER_ANISOTROPIC, false));

    FIFE::TextureParamsInput in;
    in.filtering  = FIFE::TEXTURE_FILTER_NONE;
    in.mipmapping = false;
    CHECK_FALSE(FIFE::makeTextureParams(in).dilateAlpha);
    in.mipmapping = true;
    CHECK(FIFE::makeTextureParams(in).dilateAlpha);
}
