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
#include "audio/soundmanager.h"
#include "fixture.h"
#include "util/base/exception.h"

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
