// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

TEST_CASE("SoundManager::init is idempotent", "[core][audio][manager]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());
    ALCcontext* const context = soundmanager.getContext();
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
