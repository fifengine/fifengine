// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <span>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/memorysounddecoder.h"
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

TEST_CASE("MemorySoundDecoder describes PCM format", "[core][audio][memory]")
{
    std::array<uint8_t, 8> const pcm{};
    FIFE::MemorySoundDecoder const decoder(pcm, 22050, false, false);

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
    std::span<uint8_t const> const buffer(static_cast<uint8_t const *>(decoder.getBuffer()), 4);
    REQUIRE(std::ranges::equal(buffer, std::array<uint8_t, 4>{4, 5, 6, 7}));
    decoder.releaseBuffer();

    REQUIRE(decoder.decode(16));
    REQUIRE(decoder.getBufferSize() == 0U);
}

TEST_CASE("MemorySoundDecoder reports 8-bit stereo format", "[core][audio][memory]")
{
    std::array<uint8_t, 4> const pcm{};
    FIFE::MemorySoundDecoder const decoder(pcm, 8000, true, true);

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
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz

    auto clip = manager.loadFromMemory(
        "memory-pcm", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    REQUIRE(clip);
    REQUIRE(clip->getDecoder() != nullptr);
    REQUIRE(clip->getDecoder()->getSampleRate() == 44100U);
    REQUIRE(clip->getDecoder()->getALFormat() == AL_FORMAT_MONO16);
    REQUIRE(clip->countBuffers() == 1U);

    // Same name returns the cached clip.
    REQUIRE(
        manager.loadFromMemory(
            "memory-pcm", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false) ==
        clip);
}

TEST_CASE("SoundClipManager loads OGG from memory", "[core][audio][memory]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    std::ifstream file("tests/data/left_right_test.ogg", std::ios::binary);
    REQUIRE(file.good());
    std::vector<char> const raw((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    std::vector<uint8_t> const ogg(raw.begin(), raw.end());

    FIFE::SoundClipManager manager;
    auto clip = manager.loadFromMemory("memory-ogg", ogg.data(), ogg.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_OGG);
    REQUIRE(clip);
    REQUIRE(clip->getDecoder() != nullptr);
    REQUIRE(clip->getDecoder()->getDecodedLength() > 0U);
}

TEST_CASE("MemorySoundDecoder rejects empty data and a zero sample rate", "[core][audio][memory]")
{
    std::array<uint8_t, 4> const pcm{};
    REQUIRE_THROWS_AS(FIFE::MemorySoundDecoder(std::span<uint8_t const>(), 22050, false), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(FIFE::MemorySoundDecoder(pcm, 0, false), FIFE::InvalidArgument);
}

TEST_CASE("SoundClip rejects a null decoder", "[core][audio][memory]")
{
    FIFE::SoundClip clip;
    REQUIRE_THROWS_AS(clip.loadFromDecoder(nullptr), FIFE::InvalidArgument);
}

TEST_CASE("SoundClip rebuilds its buffers after being freed", "[core][audio][memory]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto clip = manager.loadFromMemory(
        "reload-pcm", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    REQUIRE(clip->countBuffers() == 1U);

    clip->free();
    REQUIRE(clip->getState() == FIFE::IResource::RES_NOT_LOADED);

    clip->load();
    REQUIRE(clip->countBuffers() == 1U);
}

TEST_CASE("SoundClipManager streams a large memory clip and releases it on reset", "[core][audio][memory]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    std::vector<uint8_t> const pcm(std::size_t{4} * 1024 * 1024, 0);
    auto clip = manager.loadFromMemory(
        "memory-stream", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    REQUIRE(clip->isStream());

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->play();
    _init.tm->update();
    soundmanager.update();
    REQUIRE(emitter->isActive());

    emitter->reset();
    REQUIRE_FALSE(emitter->isActive());
}
