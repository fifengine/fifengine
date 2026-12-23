// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

TEST_CASE("SoundManager::init is idempotent", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    ALCcontext const * const context = soundmanager.getContext();
    REQUIRE(context != nullptr);

    // UH calls setup_sound() on every settings toggle: a second init must not
    // replace (and leak) the device and context.
    soundmanager.init();
    CHECK(soundmanager.isActive());
    CHECK(soundmanager.getContext() == context);
}

TEST_CASE("SoundManager::getEmitter returns nullptr for invalid ids", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    // No emitter was created yet: the empty id must not throw.
    CHECK(soundmanager.getEmitter(0) == nullptr);

    auto* emitter = soundmanager.createEmitter();
    REQUIRE(emitter != nullptr);
    CHECK(soundmanager.getEmitter(emitter->getId()) == emitter);
    CHECK(soundmanager.getEmitter(emitter->getId() + 1) == nullptr);
    CHECK(soundmanager.getEmitter(9999) == nullptr);
}

TEST_CASE("SoundManager mute is idempotent and survives volume changes", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    soundmanager.setVolume(0.8F);
    soundmanager.mute();
    soundmanager.mute();          // a repeated mute must not lose the restore value
    soundmanager.setVolume(0.5F); // changing the volume while muted stays silent

    ALfloat gain = 1.0F;
    alGetListenerf(AL_GAIN, &gain);
    CHECK(gain == Catch::Approx(0.0F));

    soundmanager.unmute();
    alGetListenerf(AL_GAIN, &gain);
    CHECK(gain == Catch::Approx(0.5F));
}

TEST_CASE("SoundManager round-trips listener properties", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    soundmanager.setListenerPosition(FIFE::AudioSpaceCoordinate(1.0, 2.0, 3.0));
    FIFE::AudioSpaceCoordinate const position = soundmanager.getListenerPosition();
    CHECK(position.x == Catch::Approx(1.0));
    CHECK(position.y == Catch::Approx(2.0));
    CHECK(position.z == Catch::Approx(3.0));

    soundmanager.setListenerVelocity(FIFE::AudioSpaceCoordinate(4.0, 5.0, 6.0));
    FIFE::AudioSpaceCoordinate const velocity = soundmanager.getListenerVelocity();
    CHECK(velocity.x == Catch::Approx(4.0));
    CHECK(velocity.y == Catch::Approx(5.0));
    CHECK(velocity.z == Catch::Approx(6.0));

    soundmanager.setListenerOrientation(FIFE::AudioSpaceCoordinate(0.0, 0.0, -1.0));
    FIFE::AudioSpaceCoordinate const orientation = soundmanager.getListenerOrientation();
    CHECK(orientation.x == Catch::Approx(0.0));
    CHECK(orientation.y == Catch::Approx(0.0));
    CHECK(orientation.z == Catch::Approx(-1.0));

    soundmanager.setDopplerFactor(0.5F);
    CHECK(soundmanager.getDopplerFactor() == Catch::Approx(0.5F));
    soundmanager.setDopplerFactor(-1.0F); // invalid values are ignored
    CHECK(soundmanager.getDopplerFactor() == Catch::Approx(0.5F));

    soundmanager.setListenerMaxDistance(10.0F);
    CHECK(soundmanager.getListenerMaxDistance() == Catch::Approx(10.0F));

    soundmanager.setDistanceModel(FIFE::SD_DISTANCE_LINEAR);
    CHECK(soundmanager.getDistanceModel() == FIFE::SD_DISTANCE_LINEAR);
    CHECK(alGetInteger(AL_DISTANCE_MODEL) == AL_LINEAR_DISTANCE);
}

TEST_CASE("SoundManager controls a group of emitters", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "group-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    auto* first  = soundmanager.createEmitter();
    auto* second = soundmanager.createEmitter();
    for (auto* emitter : {first, second}) {
        emitter->setSoundClip(clip);
        emitter->setLooping(true);
        emitter->setGroup("sfx");
    }

    _init.tm->update();
    soundmanager.play("sfx");
    soundmanager.update();
    REQUIRE(first->isActive());
    REQUIRE(second->isActive());
    REQUIRE(first->getState() == FIFE::SD_PLAYING_STATE);

    soundmanager.pause("sfx");
    CHECK(first->getState() == FIFE::SD_PAUSED_STATE);
    CHECK(second->getState() == FIFE::SD_PAUSED_STATE);

    soundmanager.play("sfx");
    CHECK(first->getState() == FIFE::SD_PLAYING_STATE);

    soundmanager.rewind("sfx");
    CHECK(first->getCursor(FIFE::SD_TIME_POS) == Catch::Approx(0.0F).margin(0.01F));

    soundmanager.setGain("sfx", 0.5F);
    CHECK(first->getGain() == Catch::Approx(0.5F));
    soundmanager.setMaxGain("sfx", 0.75F);
    CHECK(first->getMaxGain() == Catch::Approx(0.75F));
    soundmanager.setMinGain("sfx", 0.25F);
    CHECK(first->getMinGain() == Catch::Approx(0.25F));

    soundmanager.stop("sfx");
    CHECK(first->getState() == FIFE::SD_STOPPED_STATE);

    // Unknown groups are ignored.
    REQUIRE_NOTHROW(soundmanager.play("unknown"));
    REQUIRE_NOTHROW(soundmanager.pause("unknown"));
    REQUIRE_NOTHROW(soundmanager.stop("unknown"));
    REQUIRE_NOTHROW(soundmanager.rewind("unknown"));
    REQUIRE_NOTHROW(soundmanager.setGain("unknown", 0.5F));

    soundmanager.removeGroup("sfx");
    CHECK(first->getGroup().empty());
    CHECK(second->getGroup().empty());
    soundmanager.removeGroup("sfx"); // already gone
    soundmanager.removeGroup("");    // empty name is ignored
}

TEST_CASE("SoundManager recycles sources when they run out", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "source-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    std::vector<FIFE::SoundEmitter*> emitters;
    emitters.reserve(FIFE::MAX_SOURCES + 4);
    for (uint16_t i = 0; i < (FIFE::MAX_SOURCES + 4); ++i) {
        auto* emitter = soundmanager.createEmitter();
        emitter->setSoundClip(clip);
        emitter->setLooping(true);
        emitters.push_back(emitter);
    }

    _init.tm->update();
    soundmanager.playSynchronized(emitters);
    size_t const active = static_cast<size_t>(std::ranges::count_if(emitters, [](FIFE::SoundEmitter const * emitter) {
        return emitter->isActive();
    }));
    CHECK(active == FIFE::MAX_SOURCES);
    CHECK_FALSE(emitters.at(FIFE::MAX_SOURCES)->isActive());

    // Releasing one source lets the next waiting emitter play.
    emitters.front()->reset();
    soundmanager.update();
    CHECK(emitters.at(FIFE::MAX_SOURCES)->isActive());
}

TEST_CASE("SoundManager steals the source of a lower-priority emitter", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "priority-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    std::vector<FIFE::SoundEmitter*> emitters;
    for (uint16_t i = 0; i < FIFE::MAX_SOURCES; ++i) {
        auto* emitter = soundmanager.createEmitter();
        emitter->setSoundClip(clip);
        emitter->setLooping(true);
        emitters.push_back(emitter);
    }
    // Make one specific emitter the weakest voice.
    emitters.front()->setPriority(-1);

    _init.tm->update();
    soundmanager.playSynchronized(emitters);
    REQUIRE(emitters.back()->isActive());

    auto* urgent = soundmanager.createEmitter();
    urgent->setSoundClip(clip);
    urgent->setLooping(true);
    urgent->setPriority(10);

    soundmanager.playSynchronized({urgent});
    CHECK(urgent->isActive());
    CHECK_FALSE(emitters.front()->isActive());

    // Equal priority never steals.
    auto* normal = soundmanager.createEmitter();
    normal->setSoundClip(clip);
    normal->setLooping(true);
    soundmanager.playSynchronized({normal});
    CHECK_FALSE(normal->isActive());
}

TEST_CASE("OpenAL calls leave no error behind", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    static_cast<void>(takeOpenALError()); // drop errors from initialization

    FIFE::SoundClipManager clips;
    std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
    auto const clip = clips.loadFromMemory(
        "error-clip", pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->setPosition(FIFE::AudioSpaceCoordinate(1.0, 2.0, 3.0));
    _init.tm->update();
    emitter->play();
    soundmanager.update();
    emitter->pause();
    emitter->play();
    emitter->stop();

    CHECK(takeOpenALError() == AL_NO_ERROR);

    // The helper reports and clears an error exactly once.
    alSourcei(999999, AL_LOOPING, AL_TRUE);
    CHECK(takeOpenALError() == AL_INVALID_NAME);
    CHECK(takeOpenALError() == AL_NO_ERROR);
}
