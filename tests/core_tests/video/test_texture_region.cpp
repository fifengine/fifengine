// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <cstdint>
#include <vector>

#include "video/dummy/dummyimage.h"
#include "video/glcore/glcoreimage.h"
#include "video/image.h"
#include "video/texture_region.h"
#include <catch2/catch_approx.hpp>      // NOLINT(build/include_alpha)
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

namespace
{
    FIFE::ImagePtr makeAtlas(uint32_t width, uint32_t height)
    {
        std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4U, 255U);
        return FIFE::ImagePtr(new FIFE::DummyImage(pixels.data(), width, height));
    }
} // namespace

TEST_CASE("TextureRegion UVs match GLCore sprites", "[particle][atlas]")
{
    auto const atlas = makeAtlas(64, 64);
    FIFE::Rect const rect(8, 8, 16, 16);
    auto const sub = FIFE::ImagePtr(new FIFE::DummyImage());
    sub->useSharedImage(atlas, rect);

    auto const expected = FIFE::glcoreAtlasTexCoords(rect, 64, 64, true);
    auto const region   = FIFE::makeTextureRegion(sub);
    CHECK(region.u0 == expected.at(0));
    CHECK(region.v0 == expected.at(1));
    CHECK(region.u1 == expected.at(2));
    CHECK(region.v1 == expected.at(3));

    // Pin the half-pixel inset and the parent (not sub-image) divisor with
    // literal values; comparing two atlasTexCoords calls alone cannot catch
    // either regression.
    CHECK(region.u0 == Catch::Approx(8.5F / 64));
    CHECK(region.v0 == Catch::Approx(8.5F / 64));
    CHECK(region.u1 == Catch::Approx(23.5F / 64));
    CHECK(region.v1 == Catch::Approx(23.5F / 64));
}

TEST_CASE("TextureRegion keeps parent and pixel rect", "[particle][atlas]")
{
    auto const atlas = makeAtlas(64, 64);
    FIFE::Rect const rect(8, 8, 16, 16);
    auto const sub = FIFE::ImagePtr(new FIFE::DummyImage());
    sub->useSharedImage(atlas, rect);

    auto const region = FIFE::makeTextureRegion(sub);
    CHECK(region.image == atlas);
    CHECK(region.rect == rect);
}

TEST_CASE("DummyImage shares a region", "[particle][atlas]")
{
    auto const atlas = makeAtlas(64, 64);
    FIFE::Rect const rect(8, 8, 16, 16);
    auto const dummy = FIFE::ImagePtr(new FIFE::DummyImage());
    dummy->useSharedImage(atlas, rect);
    CHECK(dummy->isSharedImage());
    CHECK(dummy->getSubImageRect() == rect);
    CHECK(dummy->getSharedImage() == atlas);
}
