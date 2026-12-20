// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"

TEST_CASE("SoundEmitter multiplies base gain by the bus multiplier", "[core][audio][gain]")
{
    FIFE::SoundManager manager;
    FIFE::SoundEmitter emitter(&manager, 0);

    emitter.setGain(0.5F);
    emitter.setGainMultiplier(0.5F);

    REQUIRE(emitter.getGain() == 0.5F);
    REQUIRE(emitter.getGainMultiplier() == 0.5F);
    REQUIRE(emitter.getEffectiveGain() == Catch::Approx(0.25F));
}

TEST_CASE("SoundEmitter clamps a negative gain multiplier", "[core][audio][gain]")
{
    FIFE::SoundManager manager;
    FIFE::SoundEmitter emitter(&manager, 0);

    emitter.setGainMultiplier(-1.0F);
    REQUIRE(emitter.getGainMultiplier() == 0.0F);
    REQUIRE(emitter.getEffectiveGain() == 0.0F);
}
