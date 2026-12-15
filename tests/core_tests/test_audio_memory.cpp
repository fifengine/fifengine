// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/memorysounddecoder.h"
#include "audio/soundclipmanager.h"
#include "audio/soundmanager.h"
#include "fixture.h"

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

TEST_CASE("SoundClipManager loads PCM from memory", "[core][audio][memory]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    std::vector<uint8_t> const pcm(4410 * 2, 0); // 0.1 s mono 16-bit at 44100 Hz

    auto clip = manager.loadFromMemory("memory-pcm", pcm.data(), pcm.size(),
                                       FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    REQUIRE(clip);
    REQUIRE(clip->getDecoder() != nullptr);
    REQUIRE(clip->getDecoder()->getSampleRate() == 44100U);
    REQUIRE(clip->getDecoder()->getALFormat() == AL_FORMAT_MONO16);
    REQUIRE(clip->countBuffers() == 1U);

    // Same name returns the cached clip.
    REQUIRE(manager.loadFromMemory("memory-pcm", pcm.data(), pcm.size(),
                                   FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false) == clip);
}

TEST_CASE("SoundClipManager loads OGG from memory", "[core][audio][memory]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    std::ifstream file("tests/data/left_right_test.ogg", std::ios::binary);
    REQUIRE(file.good());
    std::vector<char> const raw((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
    std::vector<uint8_t> const ogg(raw.begin(), raw.end());

    FIFE::SoundClipManager manager;
    auto clip = manager.loadFromMemory("memory-ogg", ogg.data(), ogg.size(),
                                       FIFE::MemoryAudioFormat::MEMORY_AUDIO_OGG);
    REQUIRE(clip);
    REQUIRE(clip->getDecoder() != nullptr);
    REQUIRE(clip->getDecoder()->getDecodedLength() > 0U);
}
