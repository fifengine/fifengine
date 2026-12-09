// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include <cstdint>
#include <vector>

#include "video/alpha_dilation.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)

TEST_CASE("Dilation copies opaque RGB into transparent pixels", "[texture][dilation]")
{
    std::vector<uint8_t> px(3 * 3 * 4, 0);
    px[(1 * 3 + 1) * 4 + 0] = 255;
    px[(1 * 3 + 1) * 4 + 3] = 255;

    FIFE::dilateAlphaEdges(px.data(), 3, 3, 3 * 4);

    for (size_t i = 0; i < 9; ++i) {
        if (i == 4) {
            continue;
        }
        CHECK(px[i * 4 + 0] == 255);
        CHECK(px[i * 4 + 1] == 0);
        CHECK(px[i * 4 + 2] == 0);
        CHECK(px[i * 4 + 3] == 0);
    }
}

TEST_CASE("Dilation is idempotent and leaves opaque pixels alone", "[texture][dilation]")
{
    // One opaque seed surrounded by transparent neighbours, so the first
    // pass actually spreads and the second pass has something to compare.
    std::vector<uint8_t> px(3 * 3 * 4, 0);
    px[(1 * 3 + 1) * 4 + 0] = 200;
    px[(1 * 3 + 1) * 4 + 1] = 100;
    px[(1 * 3 + 1) * 4 + 2] = 50;
    px[(1 * 3 + 1) * 4 + 3] = 255;

    auto const original = px;
    FIFE::dilateAlphaEdges(px.data(), 3, 3, 3 * 4);
    auto const once = px;
    // Guard against a vacuous check: the seed must have reached a neighbour.
    CHECK(px[0] == 200);
    CHECK(px[1] == 100);
    CHECK(px[2] == 50);
    CHECK(px[3] == 0);

    FIFE::dilateAlphaEdges(px.data(), 3, 3, 3 * 4);
    CHECK(px == once);

    size_t const center = (1 * 3 + 1) * 4;
    CHECK(px[center + 0] == original[center + 0]);
    CHECK(px[center + 1] == original[center + 1]);
    CHECK(px[center + 2] == original[center + 2]);
    CHECK(px[center + 3] == 255);
}

TEST_CASE("Dilation is a no-op without transparency and preserves pitch padding", "[texture][dilation]")
{
    std::vector<uint8_t> opaque(2 * 2 * 4, 255);
    auto const before = opaque;
    FIFE::dilateAlphaEdges(opaque.data(), 2, 2, 2 * 4);
    CHECK(opaque == before);

    std::vector<uint8_t> padded(2 * 2 * 8, 0xAA);
    padded[(0 * 8) + 0] = 255;
    padded[(0 * 8) + 3] = 255;
    padded[(1 * 8) + 0] = 0;
    padded[(1 * 8) + 3] = 0;
    FIFE::dilateAlphaEdges(padded.data(), 2, 2, 8);
    CHECK(padded[(0 * 8) + 4] == 0xAA);
    CHECK(padded[(1 * 8) + 4] == 0xAA);
    CHECK(padded[(1 * 8) + 0] == 255);
    CHECK(padded[(1 * 8) + 3] == 0);
}
