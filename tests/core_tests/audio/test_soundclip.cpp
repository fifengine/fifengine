// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclip.h"
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

namespace
{
    FIFE::SoundClipPtr makePcmClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }

    FIFE::SoundClipPtr makeStreamClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(std::size_t{4} * 1024 * 1024, 0); // above MAX_KEEP_IN_MEM
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("SoundClip rejects names that are not ogg files", "[core][audio][clip]")
{
    // Short names must not underflow the suffix check.
    for (std::string const name : {"", "a", "mp3", "a.ogg.wav"})
    {
        FIFE::SoundClip clip(name);
        REQUIRE_THROWS_AS(clip.load(), FIFE::InvalidFormat);
    }
}

TEST_CASE("SoundClip accessors are safe before load and after free", "[core][audio][clip]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    auto clip = makePcmClip(manager, "clip-accessors");
    REQUIRE(clip->countBuffers() == 1U);

    clip->free();
    CHECK(clip->getState() == FIFE::IResource::RES_NOT_LOADED);
    CHECK(clip->countBuffers() == 0U);
    CHECK(clip->getBuffers() == nullptr);

    clip->load();
    CHECK(clip->getState() == FIFE::IResource::RES_LOADED);
    CHECK(clip->countBuffers() == 1U);
}

TEST_CASE("SoundClip::free resets the stream state and reload rebuilds it", "[core][audio][clip]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    auto clip = makeStreamClip(manager, "clip-stream");
    REQUIRE(clip->isStream());

    clip->free();
    CHECK(clip->getState() == FIFE::IResource::RES_NOT_LOADED);
    CHECK_FALSE(clip->isStream());
    CHECK(clip->getBuffers() == nullptr);

    clip->load();
    CHECK(clip->getState() == FIFE::IResource::RES_LOADED);
    CHECK(clip->isStream());
}

TEST_CASE("An ogg clip survives free and reload", "[core][audio][clip]")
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
    auto clip = manager.loadFromMemory("clip-ogg", ogg.data(), ogg.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_OGG);
    REQUIRE(clip->getState() == FIFE::IResource::RES_LOADED);
    size_t const size = clip->getSize();
    REQUIRE(size > 0);

    clip->free();
    REQUIRE(clip->getState() == FIFE::IResource::RES_NOT_LOADED);

    clip->load();
    CHECK(clip->getState() == FIFE::IResource::RES_LOADED);
    CHECK(clip->getSize() == size);
}

TEST_CASE("A streaming clip starts one stream and only when the emitter is active", "[core][audio][emitter][stream]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager manager;
    auto const clip = makeStreamClip(manager, "attach-stream");
    REQUIRE(clip->isStream());

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    // No source yet: attaching must not consume the decoder into a stream.
    CHECK(clip->getBuffers(0) == nullptr);

    soundmanager.playSynchronized({emitter});
    REQUIRE(emitter->isActive());
    CHECK(clip->getBuffers(0) != nullptr);
    // The attach ran again from syncData(); it must reuse the open stream.
    CHECK(clip->getBuffers(1) == nullptr);

    emitter->reset();
    CHECK(clip->getBuffers(0) == nullptr);
}
