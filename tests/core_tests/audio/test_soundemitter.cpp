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
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

namespace
{
    FIFE::SoundClipPtr makePcmClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0); // 0.1 s mono 16-bit at 44100 Hz
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }

    class ReleasingListener : public FIFE::SoundEmitterListener
    {
        public:
            explicit ReleasingListener(FIFE::SoundEmitter* emitter) : m_emitter(emitter)
            {
            }

            void onSoundFinished(uint32_t emitterId, uint32_t soundClipId) override
            {
                static_cast<void>(emitterId);
                static_cast<void>(soundClipId);
                m_emitter->release();
            }

        private:
            FIFE::SoundEmitter* m_emitter;
    };
} // namespace

TEST_CASE("Releasing an emitter from a finish listener is safe", "[core][audio][emitter][lifetime]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "listener-release");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    uint32_t const id = emitter->getId();
    ReleasingListener listener(emitter);
    emitter->addListener(&listener);

    _init.tm->update();
    emitter->play();
    soundmanager.update();

    // Let the clip finish: update() -> stop() -> listener -> release().
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    soundmanager.update();

    CHECK(soundmanager.getEmitter(id) == nullptr);
    soundmanager.update();
}

TEST_CASE("SoundEmitter::release defers destruction to the next update", "[core][audio][emitter][lifetime]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "release-clip");

    auto* emitter = soundmanager.createEmitter();
    REQUIRE(emitter != nullptr);
    emitter->setSoundClip(clip);
    uint32_t const id    = emitter->getId();
    int64_t const before = clip.use_count();

    emitter->release();
    CHECK(soundmanager.getEmitter(id) == nullptr);
    // The emitter object must outlive the release() call; only the next
    // SoundManager::update() may destroy it.
    CHECK(clip.use_count() == before);

    soundmanager.update();
    CHECK(clip.use_count() == before - 1);
}

TEST_CASE("SoundEmitter fade-in ramps the effective gain", "[core][audio][emitter][fade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "fade-in-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->setGain(1.0F);

    _init.tm->update(); // establish a clock before scheduling the fade
    emitter->play(1.0F, 0.0F);

    // The base gain is untouched; only the effective gain ramps.
    CHECK(emitter->getGain() == Catch::Approx(1.0F));
    CHECK(emitter->getEffectiveGain() == Catch::Approx(0.0F).margin(0.001F));

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    emitter->update();
    CHECK(emitter->getEffectiveGain() > 0.0F);
    CHECK(emitter->getEffectiveGain() < 1.0F);

    std::this_thread::sleep_for(std::chrono::milliseconds(900));
    _init.tm->update();
    emitter->update();
    CHECK(emitter->getEffectiveGain() == Catch::Approx(1.0F));
}

TEST_CASE("A fade-out completes while a fade-in is running", "[core][audio][emitter][fade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "fade-overlap-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->setLooping(true);

    _init.tm->update();
    emitter->play(5.0F, 0.2F); // long fade in, short fade out

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    _init.tm->update();
    emitter->update();
    CHECK(emitter->getState() == FIFE::SD_STOPPED_STATE);
}

TEST_CASE("setGain during a fade is not overwritten when the fade ends", "[core][audio][emitter][fade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "fade-gain-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);

    _init.tm->update();
    emitter->play(1.0F, 0.0F);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    emitter->update();
    emitter->setGain(0.25F);

    std::this_thread::sleep_for(std::chrono::milliseconds(900));
    _init.tm->update();
    emitter->update();
    CHECK(emitter->getGain() == Catch::Approx(0.25F));
    CHECK(emitter->getEffectiveGain() == Catch::Approx(0.25F));
}

TEST_CASE("stop with no time stops immediately", "[core][audio][emitter][fade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "stop-now-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    _init.tm->update();
    emitter->play();
    REQUIRE(emitter->getState() == FIFE::SD_PLAYING_STATE);

    emitter->stop(0.0F);
    CHECK(emitter->getState() == FIFE::SD_STOPPED_STATE);
}

TEST_CASE("Pausing and resuming keeps a fade running", "[core][audio][emitter][fade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "fade-pause-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);

    _init.tm->update();
    emitter->play(1.0F, 0.0F);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    _init.tm->update();
    emitter->update();
    float const beforePause = emitter->getEffectiveGain();
    REQUIRE(beforePause > 0.0F);
    REQUIRE(beforePause < 1.0F);

    emitter->pause();
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    _init.tm->update();
    emitter->play(); // resume

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    _init.tm->update();
    emitter->update();
    // The 400 ms pause must not count as fade time.
    CHECK(emitter->getEffectiveGain() < 1.0F);
    CHECK(emitter->getEffectiveGain() > beforePause);
}

TEST_CASE("A source assigned before play attaches the clip", "[core][audio][emitter]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "pre-source-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->setLooping(true);

    _init.tm->update();
    soundmanager.update(); // gives the emitter a source although it never played
    REQUIRE(emitter->isActive());

    ALint queued = 0;
    alGetSourcei(emitter->getSource(), AL_BUFFERS_QUEUED, &queued);
    CHECK(queued > 0);

    emitter->play();
    CHECK(emitter->getState() == FIFE::SD_PLAYING_STATE);
}

TEST_CASE("SoundEmitter::reset clears playback state and group membership", "[core][audio][emitter][reset]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "reset-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    emitter->setGroup("music");
    emitter->setGainMultiplier(0.5F);
    _init.tm->update();
    emitter->play();
    soundmanager.update();
    REQUIRE(emitter->isActive());

    // Documented contract: reset() detaches the emitter from its group and
    // drops the bus multiplier; clients must re-assign both afterwards.
    emitter->reset();
    CHECK_FALSE(emitter->isActive());
    CHECK(emitter->getGroup().empty());
    CHECK(emitter->getGainMultiplier() == Catch::Approx(1.0F));

    emitter->setSoundClip(clip);
    emitter->setGroup("music");
    emitter->play();
    soundmanager.update();
    CHECK(emitter->getState() == FIFE::SD_PLAYING_STATE);
}

TEST_CASE("SoundEmitter exposes clip format and round-trips cursor and position", "[core][audio][emitter]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const clip = makePcmClip(clips, "cursor-clip");

    auto* emitter = soundmanager.createEmitter();
    emitter->setSoundClip(clip);
    _init.tm->update();
    emitter->play();
    soundmanager.update();
    REQUIRE(emitter->isActive());

    CHECK(emitter->getDuration() == 100U);
    CHECK(emitter->getSampleRate() == 44100U);
    CHECK(emitter->getBitResolution() == 16);
    CHECK_FALSE(emitter->isStereo());
    CHECK(emitter->getDecodedLength() == 8820U);

    emitter->setCursor(FIFE::SD_TIME_POS, 0.05F);
    CHECK(emitter->getCursor(FIFE::SD_TIME_POS) == Catch::Approx(0.05F).margin(0.02F));

    emitter->setPosition(FIFE::AudioSpaceCoordinate(1.0, 2.0, 3.0));
    CHECK(emitter->isPosition());
    CHECK(emitter->getPosition().x == Catch::Approx(1.0));
    emitter->setPosition(FIFE::AudioSpaceCoordinate(0.0, 0.0, 0.0));
    CHECK_FALSE(emitter->isPosition());

    emitter->setLooping(true);
    CHECK(emitter->isLooping());
    CHECK_FALSE(emitter->isFinished());
}
