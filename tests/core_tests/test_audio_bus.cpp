// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/audiobus.h"
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

TEST_CASE("AudioBus keeps a name and clamps gain", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    REQUIRE(bus.getName() == "music");

    bus.setGain(-1.0F);
    REQUIRE(bus.getGain() == 0.0F);

    bus.setGain(0.5F);
    REQUIRE(bus.getGain() == 0.5F);
}

TEST_CASE("AudioBus converts decibels", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    bus.setGainDb(-6.0206F);
    REQUIRE(bus.getGain() == Catch::Approx(0.5F).margin(0.001F));
    REQUIRE(bus.getGainDb() == Catch::Approx(-6.0206F).margin(0.01F));

    bus.setGain(0.0F);
    REQUIRE(std::isinf(bus.getGainDb()));
}

TEST_CASE("AudioBus mute zeroes the current gain but keeps the gain", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    bus.setGain(0.5F);
    bus.setMuted(true);
    REQUIRE(bus.getCurrentGain() == 0.0F);
    REQUIRE(bus.getGain() == 0.5F);

    bus.setMuted(false);
    REQUIRE(bus.getCurrentGain() == 0.5F);
}

TEST_CASE("AudioBus fades linearly", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    bus.setGain(1.0F);
    bus.fadeTo(0.0F, 1.0F);
    REQUIRE(bus.isFading());

    bus.update(500);
    REQUIRE(bus.getCurrentGain() == Catch::Approx(0.5F));

    bus.update(1000);
    REQUIRE(bus.getCurrentGain() == Catch::Approx(0.0F));
    REQUIRE_FALSE(bus.isFading());
}

TEST_CASE("AudioBus cancels a fade when gain is set", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    bus.fadeTo(0.0F, 1.0F);
    bus.setGain(0.25F);
    bus.update(500);
    REQUIRE(bus.getCurrentGain() == Catch::Approx(0.25F));
}

TEST_CASE("AudioBus applies a zero-length fade immediately", "[core][audio][bus]")
{
    FIFE::AudioBus bus("music");
    bus.fadeTo(0.25F, 0.0F);
    REQUIRE(bus.getCurrentGain() == Catch::Approx(0.25F));
    REQUIRE_FALSE(bus.isFading());
}

TEST_CASE("AudioBus rejects non-finite gains and fade times", "[core][audio][bus]")
{
    float const nan = std::numeric_limits<float>::quiet_NaN();
    float const inf = std::numeric_limits<float>::infinity();

    FIFE::AudioBus bus("music");
    REQUIRE_THROWS_AS(bus.setGain(nan), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(bus.setGain(inf), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(bus.setGainDb(nan), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(bus.fadeTo(0.5F, nan), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(bus.fadeTo(inf, 1.0F), FIFE::InvalidArgument);

    // A huge fade time must not overflow the millisecond counter.
    bus.setGain(1.0F);
    bus.fadeTo(0.0F, std::numeric_limits<float>::max());
    bus.update(std::numeric_limits<uint64_t>::max());
    REQUIRE(bus.getCurrentGain() == Catch::Approx(0.0F));
}

TEST_CASE("Legacy group gain composes with the bus gain", "[core][audio][bus]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    auto* emitter = soundmanager.createEmitter();
    emitter->setGroup("music");
    emitter->setGain(0.5F);
    soundmanager.createBus("music")->setGain(0.5F);
    soundmanager.update();

    REQUIRE(emitter->getGain() == Catch::Approx(0.5F));
    REQUIRE(emitter->getGainMultiplier() == Catch::Approx(0.5F));
    REQUIRE(emitter->getEffectiveGain() == Catch::Approx(0.25F));

    // The legacy group setter overwrites the base gain, not the bus.
    soundmanager.setGain("music", 1.0F);
    soundmanager.update();
    REQUIRE(emitter->getGain() == Catch::Approx(1.0F));
    REQUIRE(emitter->getEffectiveGain() == Catch::Approx(0.5F));
}

TEST_CASE("SoundManager applies a bus gain to its group", "[core][audio][bus]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    auto* emitter = soundmanager.createEmitter();
    emitter->setGroup("music");

    FIFE::AudioBus* bus = soundmanager.createBus("music");
    REQUIRE(bus != nullptr);
    REQUIRE(soundmanager.createBus("music") == bus);

    bus->setGain(0.5F);
    soundmanager.update();
    REQUIRE(emitter->getGainMultiplier() == Catch::Approx(0.5F));

    soundmanager.removeBus("music");
    REQUIRE(soundmanager.getBus("music") == nullptr);
    soundmanager.update();
    REQUIRE(emitter->getGainMultiplier() == Catch::Approx(1.0F));
}

TEST_CASE("SoundManager multiplies bus and duck gains", "[core][audio][bus]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "bus-duck", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    auto* speech = soundmanager.createEmitter();
    speech->setSoundClip(clip);
    speech->setLooping(true);
    speech->setGroup("speech");
    speech->play();

    _init.tm->update();
    soundmanager.update();
    REQUIRE(speech->isActive());

    auto* music = soundmanager.createEmitter();
    music->setGroup("music");
    soundmanager.createBus("music")->setGain(0.5F);
    soundmanager.duck("music", "speech", -12.0F, 0.0F, 0.0F);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();

    REQUIRE(music->getGainMultiplier() == Catch::Approx(0.5F * FIFE::dbToLinear(-12.0F)));
}
