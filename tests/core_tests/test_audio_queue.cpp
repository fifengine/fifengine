// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

namespace
{
    FIFE::SoundClipPtr makeShortClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("SoundManager queues, cancels and interrupts sounds", "[core][audio][queue]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makeShortClip(clips, "queue-clip");

    uint32_t const first = soundmanager.queueSound(clip, "speech");
    REQUIRE(first != 0U);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == first);
    REQUIRE(soundmanager.getQueuedSoundCount("speech") == 0U);

    uint32_t const second = soundmanager.queueSound(clip, "speech");
    REQUIRE(soundmanager.getQueuedSoundCount("speech") == 1U);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == first);

    // Cancelling the current sound promotes the pending one.
    REQUIRE(soundmanager.cancelQueuedSound(first));
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == second);
    REQUIRE(soundmanager.getQueuedSoundCount("speech") == 0U);

    uint32_t const third = soundmanager.queueSound(clip, "speech", 0, true);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == third);
    REQUIRE(soundmanager.clearQueuedSounds("speech") == 0U);

    // Ids are unique across channels, so cancelling one group cannot hit another.
    uint32_t const ui = soundmanager.queueSound(clip, "ui");
    REQUIRE(ui != third);
    REQUIRE(soundmanager.cancelQueuedSound(ui));
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == third);
}

TEST_CASE("Releasing a queue emitter invalidates its channel", "[core][audio][queue]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makeShortClip(clips, "release-clip");

    uint32_t const id = soundmanager.queueSound(clip, "speech");
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == id);

    // The first emitter of a fresh SoundManager has id 0.
    soundmanager.releaseEmitter(0);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == 0U);

    uint32_t const next = soundmanager.queueSound(clip, "speech", 0, true);
    REQUIRE(next != 0U);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == next);
}

TEST_CASE("A rejected queue request leaves the channel untouched", "[core][audio][queue]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makeShortClip(clips, "reject-clip");

    uint32_t const first = soundmanager.queueSound(clip, "speech");
    REQUIRE(first != 0U);

    REQUIRE_THROWS_AS(soundmanager.queueSound(FIFE::SoundClipPtr(), "speech", 0, true), FIFE::InvalidArgument);
    REQUIRE(soundmanager.getCurrentQueuedSound("speech") == first);
}

TEST_CASE("An idle queue channel releases its emitter", "[core][audio][queue]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makeShortClip(clips, "idle-clip");

    _init.tm->update();
    REQUIRE(soundmanager.queueSound(clip, "speech") != 0U);
    soundmanager.update();
    REQUIRE(soundmanager.getEmitter(0) != nullptr);
    REQUIRE(soundmanager.getEmitter(0)->isActive());

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();

    CHECK(soundmanager.getCurrentQueuedSound("speech") == 0U);
    CHECK(soundmanager.getEmitter(0) == nullptr);
}
