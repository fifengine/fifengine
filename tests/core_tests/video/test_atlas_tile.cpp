// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstring>
#include <span>

#include "fixture.h"
#include "video/atlas_tile.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("Padded atlas tiles extrude edge colours into the gutter", "[atlas][tile]")
{
    TestFixture const _init;
    SDL_Surface* source = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(source != nullptr);
    auto src = std::span<uint32_t>(
        static_cast<uint32_t*>(source->pixels), static_cast<size_t>(source->w) * static_cast<size_t>(source->h));
    src[0] = 0xFF0000FFU; // red, opaque in RGBA32 byte order
    src[1] = 0xFF0000FFU;
    src[2] = 0xFF0000FFU;
    src[3] = 0xFF0000FFU;

    SDL_Surface* tile = FIFE::buildPaddedAtlasTile(source, 4);
    REQUIRE(tile != nullptr);
    CHECK(tile->w == 10);
    CHECK(tile->h == 10);

    auto const px = std::span<uint32_t const>(
        static_cast<uint32_t const *>(tile->pixels),
        static_cast<size_t>(tile->pitch / 4) * static_cast<size_t>(tile->h));
    auto const stride = static_cast<size_t>(tile->pitch / 4);
    CHECK(px[0] == src[0]);                  // top-left gutter
    CHECK(px[(4U * stride) + 4U] == src[0]); // content origin
    CHECK(px[(9U * stride) + 9U] == src[0]); // bottom-right gutter

    SDL_DestroySurface(tile);
    SDL_DestroySurface(source);
}

TEST_CASE("Gutter zero returns the source content unchanged", "[atlas][tile]")
{
    TestFixture const _init;
    SDL_Surface* source = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(source != nullptr);
    SDL_FillSurfaceRect(source, nullptr, 0xFF00FF00U);

    SDL_Surface* tile = FIFE::buildPaddedAtlasTile(source, 0);
    REQUIRE(tile != nullptr);
    CHECK(tile->w == 2);
    CHECK(tile->h == 2);
    CHECK(std::memcmp(tile->pixels, source->pixels, 2 * static_cast<size_t>(source->pitch)) == 0);

    SDL_DestroySurface(tile);
    SDL_DestroySurface(source);
}
