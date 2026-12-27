// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <cstdint>
#include <limits>

#include "glcore_test_env.h"
#include "video/glcore/glcore_bridge.h"
#include "video/glcore/renderbackendgl.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("GLCore bridge maps backend settings into policy", "[glcore][texture][policy]")
{
    FIFE::RenderBackendGL backend({.r = 0, .g = 0, .b = 0, .a = 255}, glcore_test::testContextConfig(), "bridge");
    backend.init("");
    backend.setTextureFiltering(FIFE::TEXTURE_FILTER_TRILINEAR);
    backend.setMipmappingEnabled(true);

    bool const supportsMaxLevel = backend.supportsTextureMaxLevel();
    CHECK(supportsMaxLevel == (glcore_test::testContextConfig().profile != FIFE::GLProfile::ES2));

    auto full = FIFE::glcoreTextureParams(64, 64, std::numeric_limits<uint32_t>::max());
    CHECK(full.generateMipmaps);
    CHECK(full.maxLevel == 6);
    CHECK(full.minFilter == FIFE::TextureMinFilter::LinearMipmapLinear);

    auto capped = FIFE::glcoreTextureParams(64, 64, 2);
    if (supportsMaxLevel) {
        CHECK(capped.generateMipmaps);
        CHECK(capped.maxLevel == 2);
    } else {
        // Core ES2 cannot clamp a partial chain, so a capped page is not mipmapped.
        CHECK_FALSE(capped.generateMipmaps);
        CHECK(capped.maxLevel == 0);
    }
}
