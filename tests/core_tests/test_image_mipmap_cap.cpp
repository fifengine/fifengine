// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <cstdint>
#include <limits>

#include "video/dummy/dummyimage.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("Images default to a full mipmap chain and expose their cap", "[texture][image]")
{
    uint8_t const data[16]{255, 255, 255, 255, 255, 255, 255, 255,
                           255, 255, 255, 255, 255, 255, 255, 255};
    FIFE::DummyImage image(data, 2, 2);
    CHECK(image.getMipmapLevelCap() == std::numeric_limits<uint32_t>::max());
    image.setMipmapLevelCap(2);
    CHECK(image.getMipmapLevelCap() == 2);
    image.setMipmapLevelCap(0);
    CHECK(image.getMipmapLevelCap() == 0);
}
