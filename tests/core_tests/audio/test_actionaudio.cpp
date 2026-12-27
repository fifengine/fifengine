// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/actionaudio.h"

TEST_CASE("ActionAudio starts with emitter defaults", "[core][audio][actionaudio]")
{
    FIFE::ActionAudio const audio;
    CHECK(audio.getSoundFileName().empty());
    CHECK(audio.getGroupName().empty());
    CHECK(audio.getGain() == Catch::Approx(1.0F));
    CHECK(audio.getMaxGain() == Catch::Approx(1.0F));
    CHECK(audio.getMinGain() == Catch::Approx(0.0F));
    CHECK(audio.getReferenceDistance() == Catch::Approx(1.0F));
    CHECK(audio.getMaxDistance() == Catch::Approx(1000000.0F));
    CHECK(audio.getRolloff() == Catch::Approx(1.0F));
    CHECK(audio.getPitch() == Catch::Approx(1.0F));
    CHECK(audio.getConeInnerAngle() == Catch::Approx(360.0F));
    CHECK(audio.getConeOuterAngle() == Catch::Approx(360.0F));
    CHECK(audio.getConeOuterGain() == Catch::Approx(0.0F));
    CHECK_FALSE(audio.isLooping());
    CHECK_FALSE(audio.isRelativePositioning());
    CHECK_FALSE(audio.isDirection());
}

TEST_CASE("ActionAudio stores every emitter setting", "[core][audio][actionaudio]")
{
    FIFE::ActionAudio audio;
    audio.setSoundFileName("boom.ogg");
    audio.setGroupName("effects");
    audio.setGain(0.5F);
    audio.setMaxGain(0.9F);
    audio.setMinGain(0.1F);
    audio.setReferenceDistance(2.0F);
    audio.setMaxDistance(42.0F);
    audio.setRolloff(0.5F);
    audio.setPitch(2.0F);
    audio.setConeInnerAngle(90.0F);
    audio.setConeOuterAngle(180.0F);
    audio.setConeOuterGain(0.25F);
    audio.setVelocity(FIFE::AudioSpaceCoordinate(1.0, 2.0, 3.0));
    audio.setLooping(true);
    audio.setRelativePositioning(true);
    audio.setDirection(true);

    CHECK(audio.getSoundFileName() == "boom.ogg");
    CHECK(audio.getGroupName() == "effects");
    CHECK(audio.getGain() == Catch::Approx(0.5F));
    CHECK(audio.getMaxGain() == Catch::Approx(0.9F));
    CHECK(audio.getMinGain() == Catch::Approx(0.1F));
    CHECK(audio.getReferenceDistance() == Catch::Approx(2.0F));
    CHECK(audio.getMaxDistance() == Catch::Approx(42.0F));
    CHECK(audio.getRolloff() == Catch::Approx(0.5F));
    CHECK(audio.getPitch() == Catch::Approx(2.0F));
    CHECK(audio.getConeInnerAngle() == Catch::Approx(90.0F));
    CHECK(audio.getConeOuterAngle() == Catch::Approx(180.0F));
    CHECK(audio.getConeOuterGain() == Catch::Approx(0.25F));
    CHECK(audio.getVelocity().x == Catch::Approx(1.0));
    CHECK(audio.getVelocity().y == Catch::Approx(2.0));
    CHECK(audio.getVelocity().z == Catch::Approx(3.0));
    CHECK(audio.isLooping());
    CHECK(audio.isRelativePositioning());
    CHECK(audio.isDirection());
}
