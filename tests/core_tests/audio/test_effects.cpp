// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <limits>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/effects/soundeffect.h"
#include "audio/effects/soundeffectmanager.h"
#include "audio/effects/soundfilter.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

namespace
{
    struct EffectsFixture : TestFixture
    {
            FIFE::SoundManager soundmanager;
            EffectsFixture()
            {
                soundmanager.init();
            }
    };
} // namespace

TEST_CASE("SoundEffectManager creates and deletes effects and filters", "[core][audio][effects]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    ALCdevice* const device = alcGetContextsDevice(alcGetCurrentContext());
    REQUIRE(device != nullptr);

    FIFE::SoundEffectManager manager;
    manager.init(device);

    auto* effect = manager.createSoundEffect(FIFE::SE_EFFECT_REVERB);
    REQUIRE(effect != nullptr);
    CHECK(effect->getEffectType() == FIFE::SE_EFFECT_REVERB);
    CHECK_FALSE(effect->isEnabled());

    auto* filter = manager.createSoundFilter(FIFE::SF_FILTER_LOWPASS);
    REQUIRE(filter != nullptr);
    CHECK(filter->getFilterType() == FIFE::SF_FILTER_LOWPASS);

    if (manager.isActive()) {
        manager.enableSoundEffect(effect);
        CHECK(effect->isEnabled());
        CHECK(effect->getSlotId() != 0U);
        manager.enableSoundEffect(effect); // second enable is a no-op
        CHECK(effect->isEnabled());

        manager.addSoundFilterToSoundEffect(effect, filter);
        CHECK(effect->getFilter() == filter);
        manager.removeSoundFilterFromSoundEffect(effect, filter);
        CHECK(effect->getFilter() == nullptr);

        manager.disableSoundEffect(effect);
        CHECK_FALSE(effect->isEnabled());
        manager.disableSoundEffect(effect); // second disable is a no-op
        CHECK_FALSE(effect->isEnabled());
    }

    manager.deleteSoundEffect(effect);
    manager.deleteSoundFilter(filter);
}

TEST_CASE("SoundEffectManager ignores null effects, filters and emitters", "[core][audio][effects]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    ALCdevice* const device = alcGetContextsDevice(alcGetCurrentContext());
    REQUIRE(device != nullptr);

    FIFE::SoundEffectManager manager;
    manager.init(device);

    auto* effect = manager.createSoundEffect(FIFE::SE_EFFECT_REVERB);
    REQUIRE(effect != nullptr);

    REQUIRE_NOTHROW(manager.enableSoundEffect(nullptr));
    REQUIRE_NOTHROW(manager.disableSoundEffect(nullptr));
    REQUIRE_NOTHROW(manager.deleteSoundEffect(nullptr));
    REQUIRE_NOTHROW(manager.addEmitterToSoundEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.removeEmitterFromSoundEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.addSoundFilterToSoundEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.removeSoundFilterFromSoundEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.activateEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.deactivateEffect(effect, nullptr));
    REQUIRE_NOTHROW(manager.deleteSoundFilter(nullptr));
    REQUIRE_NOTHROW(manager.enableDirectSoundFilter(nullptr));
    REQUIRE_NOTHROW(manager.disableDirectSoundFilter(nullptr));
    REQUIRE_NOTHROW(manager.addEmitterToDirectSoundFilter(nullptr, nullptr));
    REQUIRE_NOTHROW(manager.removeEmitterFromDirectSoundFilter(nullptr, nullptr));
    REQUIRE_NOTHROW(manager.activateFilter(nullptr, nullptr));
    REQUIRE_NOTHROW(manager.deactivateFilter(nullptr, nullptr));

    manager.deleteSoundEffect(effect);
}

TEST_CASE("Releasing an emitter unregisters it from its direct filter", "[core][audio][effects]")
{
    EffectsFixture _init;

    auto* filter = _init.soundmanager.createSoundFilter(FIFE::SF_FILTER_LOWPASS);
    REQUIRE(filter != nullptr);
    auto* emitter = _init.soundmanager.createEmitter();
    REQUIRE(emitter != nullptr);

    _init.soundmanager.addEmitterToDirectSoundFilter(filter, emitter);
    REQUIRE(emitter->getDirectFilter() == filter);

    emitter->release();
    _init.soundmanager.update(); // destroys the pending emitter

    // The filter registry must not keep the freed emitter.
    _init.soundmanager.enableDirectSoundFilter(filter);
    _init.soundmanager.disableDirectSoundFilter(filter);
    _init.soundmanager.deleteSoundFilter(filter);
}

TEST_CASE("SoundFilter clamps gains and keeps its type while enabled", "[core][audio][effects]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    ALCdevice* const device = alcGetContextsDevice(alcGetCurrentContext());
    REQUIRE(device != nullptr);

    FIFE::SoundEffectManager manager;
    manager.init(device);
    auto* filter = manager.createSoundFilter(FIFE::SF_FILTER_LOWPASS);
    REQUIRE(filter != nullptr);

    filter->setGain(2.0F);
    CHECK(filter->getGain() == Catch::Approx(1.0F));
    filter->setGain(-1.0F);
    CHECK(filter->getGain() == Catch::Approx(0.0F));
    filter->setGainHf(2.0F);
    CHECK(filter->getGainHf() == Catch::Approx(1.0F));
    filter->setGainLf(-1.0F);
    CHECK(filter->getGainLf() == Catch::Approx(0.0F));

    float const nan = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_THROWS_AS(filter->setGain(nan), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(filter->setGainHf(nan), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(filter->setGainLf(nan), FIFE::InvalidArgument);

    // The OpenAL filter type is frozen while the filter is enabled.
    filter->setEnabled(true);
    filter->setFilterType(FIFE::SF_FILTER_HIGHPASS);
    CHECK(filter->getFilterType() == FIFE::SF_FILTER_LOWPASS);
    filter->setEnabled(false);
    filter->setFilterType(FIFE::SF_FILTER_HIGHPASS);
    CHECK(filter->getFilterType() == FIFE::SF_FILTER_HIGHPASS);

    manager.deleteSoundFilter(filter);
}

TEST_CASE("SoundEffect parameters clamp their documented ranges", "[core][audio][effects]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::Reverb reverb;
    reverb.setDensity(2.0F);
    CHECK(reverb.getDensity() == Catch::Approx(1.0F));
    reverb.setDensity(-1.0F);
    CHECK(reverb.getDensity() == Catch::Approx(0.0F));
    reverb.setDecayTime(1.5F);
    CHECK(reverb.getDecayTime() == Catch::Approx(1.5F));

    FIFE::Chorus chorus;
    chorus.setPhase(90);
    CHECK(chorus.getPhase() == 90);
    chorus.setWaveformTriangle(false);
    CHECK_FALSE(chorus.isWaveformTriangle());

    FIFE::EaxReverb eax;
    eax.setReflectionsPan(FIFE::AudioSpaceCoordinate(1.0, 2.0, 3.0));
    CHECK(eax.getReflectionsPan().x == Catch::Approx(1.0));
    eax.setDecayHfLimit(false);
    CHECK_FALSE(eax.isDecayHfLimit());
}

TEST_CASE("Reverb parameters round-trip", "[core][audio][effects]")
{
    EffectsFixture const _init;
    FIFE::Reverb reverb;

    reverb.setDensity(0.5F);
    CHECK(reverb.getDensity() == Catch::Approx(0.5F));
    reverb.setDiffusion(0.5F);
    CHECK(reverb.getDiffusion() == Catch::Approx(0.5F));
    reverb.setGain(0.5F);
    CHECK(reverb.getGain() == Catch::Approx(0.5F));
    reverb.setGainHf(0.5F);
    CHECK(reverb.getGainHf() == Catch::Approx(0.5F));
    reverb.setDecayTime(1.0F);
    CHECK(reverb.getDecayTime() == Catch::Approx(1.0F));
    reverb.setDecayHfRatio(1.0F);
    CHECK(reverb.getDecayHfRatio() == Catch::Approx(1.0F));
    reverb.setReflectionsGain(0.5F);
    CHECK(reverb.getReflectionsGain() == Catch::Approx(0.5F));
    reverb.setReflectionsDelay(0.1F);
    CHECK(reverb.getReflectionsDelay() == Catch::Approx(0.1F));
    reverb.setLateReverbGain(1.0F);
    CHECK(reverb.getLateReverbGain() == Catch::Approx(1.0F));
    reverb.setLateReverbDelay(0.05F);
    CHECK(reverb.getLateReverbDelay() == Catch::Approx(0.05F));
    reverb.setAirAbsorptionGainHf(0.95F);
    CHECK(reverb.getAirAbsorptionGainHf() == Catch::Approx(0.95F));
    reverb.setRoomRolloffFactor(1.0F);
    CHECK(reverb.getRoomRolloffFactor() == Catch::Approx(1.0F));
    reverb.setDecayHfLimit(false);
    CHECK_FALSE(reverb.isDecayHfLimit());
}

TEST_CASE("EaxReverb parameters round-trip", "[core][audio][effects]")
{
    EffectsFixture const _init;
    FIFE::EaxReverb reverb;

    reverb.setDensity(0.5F);
    CHECK(reverb.getDensity() == Catch::Approx(0.5F));
    reverb.setDiffusion(0.5F);
    CHECK(reverb.getDiffusion() == Catch::Approx(0.5F));
    reverb.setGain(0.5F);
    CHECK(reverb.getGain() == Catch::Approx(0.5F));
    reverb.setGainHf(0.5F);
    CHECK(reverb.getGainHf() == Catch::Approx(0.5F));
    reverb.setGainLf(0.5F);
    CHECK(reverb.getGainLf() == Catch::Approx(0.5F));
    reverb.setDecayTime(1.0F);
    CHECK(reverb.getDecayTime() == Catch::Approx(1.0F));
    reverb.setDecayHfRatio(1.0F);
    CHECK(reverb.getDecayHfRatio() == Catch::Approx(1.0F));
    reverb.setDecayLfRatio(1.0F);
    CHECK(reverb.getDecayLfRatio() == Catch::Approx(1.0F));
    reverb.setReflectionsGain(0.5F);
    CHECK(reverb.getReflectionsGain() == Catch::Approx(0.5F));
    reverb.setReflectionsDelay(0.1F);
    CHECK(reverb.getReflectionsDelay() == Catch::Approx(0.1F));
    reverb.setReflectionsPan(FIFE::AudioSpaceCoordinate(0.1, 0.2, 0.3));
    CHECK(reverb.getReflectionsPan().y == Catch::Approx(0.2));
    reverb.setLateReverbGain(1.0F);
    CHECK(reverb.getLateReverbGain() == Catch::Approx(1.0F));
    reverb.setLateReverbDelay(0.05F);
    CHECK(reverb.getLateReverbDelay() == Catch::Approx(0.05F));
    reverb.setLateReverbPan(FIFE::AudioSpaceCoordinate(0.3, 0.2, 0.1));
    CHECK(reverb.getLateReverbPan().z == Catch::Approx(0.1));
    reverb.setEchoTime(0.1F);
    CHECK(reverb.getEchoTime() == Catch::Approx(0.1F));
    reverb.setEchoDepth(0.5F);
    CHECK(reverb.getEchoDepth() == Catch::Approx(0.5F));
    reverb.setModulationTime(1.0F);
    CHECK(reverb.getModulationTime() == Catch::Approx(1.0F));
    reverb.setModulationDepth(0.5F);
    CHECK(reverb.getModulationDepth() == Catch::Approx(0.5F));
    reverb.setAirAbsorptionGainHf(0.95F);
    CHECK(reverb.getAirAbsorptionGainHf() == Catch::Approx(0.95F));
    reverb.setHfReference(5000.0F);
    CHECK(reverb.getHfReference() == Catch::Approx(5000.0F));
    reverb.setLfReference(250.0F);
    CHECK(reverb.getLfReference() == Catch::Approx(250.0F));
    reverb.setRoomRolloffFactor(1.0F);
    CHECK(reverb.getRoomRolloffFactor() == Catch::Approx(1.0F));
    reverb.setDecayHfLimit(false);
    CHECK_FALSE(reverb.isDecayHfLimit());
}

TEST_CASE("Small effect parameters round-trip", "[core][audio][effects]")
{
    EffectsFixture const _init;

    FIFE::Chorus chorus;
    chorus.setWaveformTriangle(false);
    CHECK_FALSE(chorus.isWaveformTriangle());
    chorus.setPhase(45);
    CHECK(chorus.getPhase() == 45);
    chorus.setRate(5.0F);
    CHECK(chorus.getRate() == Catch::Approx(5.0F));
    chorus.setDepth(0.5F);
    CHECK(chorus.getDepth() == Catch::Approx(0.5F));
    chorus.setFeedback(0.5F);
    CHECK(chorus.getFeedback() == Catch::Approx(0.5F));
    chorus.setDelay(0.01F);
    CHECK(chorus.getDelay() == Catch::Approx(0.01F));

    FIFE::Distortion distortion;
    distortion.setEdge(0.5F);
    CHECK(distortion.getEdge() == Catch::Approx(0.5F));
    distortion.setGain(0.5F);
    CHECK(distortion.getGain() == Catch::Approx(0.5F));
    distortion.setLowpassCutoff(10000.0F);
    CHECK(distortion.getLowpassCutoff() == Catch::Approx(10000.0F));
    distortion.setEqCenter(5000.0F);
    CHECK(distortion.getEqCenter() == Catch::Approx(5000.0F));
    distortion.setEqBandwidth(1000.0F);
    CHECK(distortion.getEqBandwidth() == Catch::Approx(1000.0F));

    FIFE::Echo echo;
    echo.setDelay(0.1F);
    CHECK(echo.getDelay() == Catch::Approx(0.1F));
    echo.setLrDelay(0.2F);
    CHECK(echo.getLrDelay() == Catch::Approx(0.2F));
    echo.setDamping(0.5F);
    CHECK(echo.getDamping() == Catch::Approx(0.5F));
    echo.setFeedback(0.5F);
    CHECK(echo.getFeedback() == Catch::Approx(0.5F));
    echo.setSpread(0.5F);
    CHECK(echo.getSpread() == Catch::Approx(0.5F));

    FIFE::Flanger flanger;
    flanger.setWaveformTriangle(false);
    CHECK_FALSE(flanger.isWaveformTriangle());
    flanger.setPhase(-90);
    CHECK(flanger.getPhase() == -90);
    flanger.setRate(5.0F);
    CHECK(flanger.getRate() == Catch::Approx(5.0F));
    flanger.setDepth(0.5F);
    CHECK(flanger.getDepth() == Catch::Approx(0.5F));
    flanger.setFeedback(0.5F);
    CHECK(flanger.getFeedback() == Catch::Approx(0.5F));
    flanger.setDelay(0.002F);
    CHECK(flanger.getDelay() == Catch::Approx(0.002F));

    FIFE::FrequencyShifter shifter;
    shifter.setFrequency(1000.0F);
    CHECK(shifter.getFrequency() == Catch::Approx(1000.0F));
    shifter.setLeftDirection(1);
    CHECK(shifter.getLeftDirection() == 1);
    shifter.setRightDirection(2);
    CHECK(shifter.getRightDirection() == 2);

    FIFE::VocalMorpher morpher;
    morpher.setPhonemeA(10);
    CHECK(morpher.getPhonemeA() == 10);
    morpher.setPhonemeB(20);
    CHECK(morpher.getPhonemeB() == 20);
    morpher.setPhonemeCoarseA(-12);
    CHECK(morpher.getPhonemeCoarseA() == -12);
    morpher.setPhonemeCoarseB(12);
    CHECK(morpher.getPhonemeCoarseB() == 12);
    morpher.setWaveform(1);
    CHECK(morpher.getWaveform() == 1);
    morpher.setRate(5.0F);
    CHECK(morpher.getRate() == Catch::Approx(5.0F));

    FIFE::PitchShifter pitch;
    pitch.setCoarseTune(-5);
    CHECK(pitch.getCoarseTune() == -5);
    pitch.setFineTune(25);
    CHECK(pitch.getFineTune() == 25);

    FIFE::RingModulator ring;
    ring.setFrequency(800.0F);
    CHECK(ring.getFrequency() == Catch::Approx(800.0F));
    ring.setHighpassCutoff(1000.0F);
    CHECK(ring.getHighpassCutoff() == Catch::Approx(1000.0F));
    ring.setWaveform(2);
    CHECK(ring.getWaveform() == 2);

    FIFE::Autowah autowah;
    autowah.setAttackTime(0.5F);
    CHECK(autowah.getAttackTime() == Catch::Approx(0.5F));
    autowah.setReleaseTime(0.5F);
    CHECK(autowah.getReleaseTime() == Catch::Approx(0.5F));
    autowah.setResonance(100.0F);
    CHECK(autowah.getResonance() == Catch::Approx(100.0F));
    autowah.setPeakGain(100.0F);
    CHECK(autowah.getPeakGain() == Catch::Approx(100.0F));

    FIFE::Compressor compressor;
    compressor.setCompressor(false);
    CHECK_FALSE(compressor.isCompressor());

    FIFE::Equalizer equalizer;
    equalizer.setLowGain(2.0F);
    CHECK(equalizer.getLowGain() == Catch::Approx(2.0F));
    equalizer.setLowCutoff(400.0F);
    CHECK(equalizer.getLowCutoff() == Catch::Approx(400.0F));
    equalizer.setMid1Gain(2.0F);
    CHECK(equalizer.getMid1Gain() == Catch::Approx(2.0F));
    equalizer.setMid1Center(1000.0F);
    CHECK(equalizer.getMid1Center() == Catch::Approx(1000.0F));
    equalizer.setMid1Width(0.5F);
    CHECK(equalizer.getMid1Width() == Catch::Approx(0.5F));
    equalizer.setMid2Gain(2.0F);
    CHECK(equalizer.getMid2Gain() == Catch::Approx(2.0F));
    equalizer.setMid2Center(4000.0F);
    CHECK(equalizer.getMid2Center() == Catch::Approx(4000.0F));
    equalizer.setMid2Width(0.5F);
    CHECK(equalizer.getMid2Width() == Catch::Approx(0.5F));
    equalizer.setHighGain(2.0F);
    CHECK(equalizer.getHighGain() == Catch::Approx(2.0F));
    equalizer.setHighCutoff(8000.0F);
    CHECK(equalizer.getHighCutoff() == Catch::Approx(8000.0F));
}
