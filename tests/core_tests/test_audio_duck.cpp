// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <chrono>
#include <cstddef>
#include <thread>
#include <vector>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

TEST_CASE("SoundManager ducks a target group while the source plays", "[core][audio][duck]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz
    auto const clip = clips.loadFromMemory(
        "duck-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    auto* source = soundmanager.createEmitter();
    source->setSoundClip(clip);
    source->setLooping(true);
    source->setGroup("speech");
    source->play();

    _init.tm->update();
    soundmanager.update(); // acquires an OpenAL source and starts playback
    REQUIRE(source->isActive());
    REQUIRE(source->getState() == FIFE::SD_PLAYING_STATE);
    REQUIRE(source->getGroup() == "speech");

    auto* target = soundmanager.createEmitter();
    target->setGroup("music");

    soundmanager.duck("music", "speech", -12.0F, 0.05F, 0.05F);
    REQUIRE(soundmanager.getDuckGainDb("music") == 0.0F);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();
    REQUIRE(soundmanager.getDuckGainDb("music") == Catch::Approx(-12.0F));
    REQUIRE(target->getGainMultiplier() == Catch::Approx(FIFE::dbToLinear(-12.0F)));

    source->stop();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();
    REQUIRE(soundmanager.getDuckGainDb("music") == Catch::Approx(0.0F));
    REQUIRE(target->getGainMultiplier() == Catch::Approx(1.0F));
}

TEST_CASE("SoundManager restores gain when a ducked group is left", "[core][audio][duck]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "ungroup-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    auto* source = soundmanager.createEmitter();
    source->setSoundClip(clip);
    source->setLooping(true);
    source->setGroup("speech");
    source->play();

    _init.tm->update();
    soundmanager.update();
    REQUIRE(source->isActive());

    auto* target = soundmanager.createEmitter();
    target->setGroup("music");

    soundmanager.duck("music", "speech", -12.0F, 0.05F, 0.05F);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();
    REQUIRE(target->getGainMultiplier() == Catch::Approx(FIFE::dbToLinear(-12.0F)));

    target->setGroup("");
    REQUIRE(target->getGainMultiplier() == Catch::Approx(1.0F));
}
