// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <string>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

namespace
{
    FIFE::SoundClipPtr makeClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
        return manager.loadFromMemory(name, pcm.data(), pcm.size(),
                                      FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("playSynchronized starts all emitters together", "[core][audio][sync]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makeClip(clips, "sync-clip");

    auto* first = soundmanager.createEmitter();
    first->setSoundClip(clip);
    auto* second = soundmanager.createEmitter();
    second->setSoundClip(clip);

    soundmanager.playSynchronized({first, second});
    _init.tm->update();
    soundmanager.update();

    REQUIRE(first->isActive());
    REQUIRE(second->isActive());
    REQUIRE(first->getState() == FIFE::SD_PLAYING_STATE);
    REQUIRE(second->getState() == FIFE::SD_PLAYING_STATE);
}

TEST_CASE("playSynchronized accepts empty input", "[core][audio][sync]")
{
    TestFixture const _init;
    FIFE::SoundManager soundmanager;
    soundmanager.init();

    soundmanager.playSynchronized({});
    REQUIRE(soundmanager.isActive());
}

TEST_CASE("playGroupSynchronized starts a whole group", "[core][audio][sync]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const clip = makeClip(clips, "group-sync-clip");

    auto* first = soundmanager.createEmitter();
    first->setSoundClip(clip);
    first->setGroup("stems");
    auto* second = soundmanager.createEmitter();
    second->setSoundClip(clip);
    second->setGroup("stems");

    soundmanager.playGroupSynchronized("stems");
    _init.tm->update();
    soundmanager.update();

    REQUIRE(first->getState() == FIFE::SD_PLAYING_STATE);
    REQUIRE(second->getState() == FIFE::SD_PLAYING_STATE);
}
