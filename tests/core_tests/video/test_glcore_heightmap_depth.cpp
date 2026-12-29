// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "video/depthmap.h"
#include "video/dummy/dummyimage.h"
#include "video/image.h"
#include <catch2/catch_approx.hpp>      // NOLINT(build/include_alpha)
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("Image depth map metadata defaults and assignment", "[video][glcore][depthmap]")
{
    FIFE::ImagePtr image = std::make_shared<FIFE::DummyImage>();

    CHECK_FALSE(image->hasDepthMap());
    CHECK((image->depthOffsetNear() == 0.0F));
    CHECK((image->depthOffsetFar() == 0.0F));

    FIFE::ImagePtr depth = std::make_shared<FIFE::DummyImage>();
    image->setDepthMap(depth, -1.0F, 2.0F);

    CHECK(image->hasDepthMap());
    CHECK((image->depthMap() == depth));
    CHECK((image->depthOffsetNear() == -1.0F));
    CHECK((image->depthOffsetFar() == 2.0F));

    image->setDepthMap(nullptr, 0.0F, 0.0F);
    CHECK_FALSE(image->hasDepthMap());
}

TEST_CASE("computeDepthFromAnchor maps anchor+offset into window", "[video][depthmap]")
{
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.09F)));
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.11F)));
}

TEST_CASE("computeDepthFromAnchor clamps and handles bad window", "[video][depthmap]")
{
    CHECK((FIFE::computeDepthFromAnchor(10.0F, -5.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.09F)));
    CHECK((FIFE::computeDepthFromAnchor(10.0F, 5.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.11F)));
    CHECK((FIFE::computeDepthFromAnchor(-10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(0.0F)));
    CHECK((FIFE::computeDepthFromAnchor(200.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F) == Catch::Approx(1.0F)));

    float const sameWindow = FIFE::computeDepthFromAnchor(10.0F, 0.5F, -1.0F, 1.0F, 5.0F, 5.0F);
    CHECK((sameWindow >= 0.0F));
    CHECK((sameWindow <= 1.0F));

    float const low  = FIFE::computeDepthFromAnchor(10.0F, 0.0F, -1.0F, 1.0F, 0.0F, 100.0F);
    float const high = FIFE::computeDepthFromAnchor(10.0F, 1.0F, -1.0F, 1.0F, 0.0F, 100.0F);
    CHECK((low < high));
}
