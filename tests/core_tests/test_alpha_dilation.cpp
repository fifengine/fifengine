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
    std::vector<uint8_t> px(4 * 4 * 4, 0);
    for (size_t i = 0; i < 16; ++i) {
        px[i * 4 + 0] = static_cast<uint8_t>(i);
        px[i * 4 + 3] = 255;
    }
    auto const original = px;
    FIFE::dilateAlphaEdges(px.data(), 4, 4, 4 * 4);
    auto const once = px;
    FIFE::dilateAlphaEdges(px.data(), 4, 4, 4 * 4);
    CHECK(px == once);
    for (size_t i = 0; i < 16; ++i) {
        CHECK(px[i * 4 + 0] == original[i * 4 + 0]);
        CHECK(px[i * 4 + 3] == 255);
    }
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
