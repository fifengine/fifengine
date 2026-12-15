// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <array>
#include <cstdint>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/memorysounddecoder.h"

TEST_CASE("MemorySoundDecoder describes PCM format", "[core][audio][memory]")
{
    std::array<uint8_t, 8> const pcm{};
    FIFE::MemorySoundDecoder decoder(pcm, 22050, false, false);

    REQUIRE(decoder.getDecodedLength() == 8U);
    REQUIRE(decoder.getSampleRate() == 22050U);
    REQUIRE_FALSE(decoder.isStereo());
    REQUIRE(decoder.getBitResolution() == 16);
    REQUIRE(decoder.getALFormat() == AL_FORMAT_MONO16);
}

TEST_CASE("MemorySoundDecoder decodes and clamps at EOF", "[core][audio][memory]")
{
    std::array<uint8_t, 8> const pcm{0, 1, 2, 3, 4, 5, 6, 7};
    FIFE::MemorySoundDecoder decoder(pcm, 22050, true, true);

    REQUIRE(decoder.setCursor(4));
    REQUIRE_FALSE(decoder.setCursor(9));

    REQUIRE_FALSE(decoder.decode(16));
    REQUIRE(decoder.getBufferSize() == 4U);
    auto const* buffer = static_cast<const uint8_t*>(decoder.getBuffer());
    REQUIRE(buffer[0] == 4);
    REQUIRE(buffer[1] == 5);
    REQUIRE(buffer[2] == 6);
    REQUIRE(buffer[3] == 7);
    decoder.releaseBuffer();

    REQUIRE(decoder.decode(16));
    REQUIRE(decoder.getBufferSize() == 0U);
}

TEST_CASE("MemorySoundDecoder reports 8-bit stereo format", "[core][audio][memory]")
{
    std::array<uint8_t, 4> const pcm{};
    FIFE::MemorySoundDecoder decoder(pcm, 8000, true, true);

    REQUIRE(decoder.getBitResolution() == 8);
    REQUIRE(decoder.getALFormat() == AL_FORMAT_STEREO8);
}
