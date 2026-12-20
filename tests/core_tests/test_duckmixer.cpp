// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <limits>
#include <string>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/duckmixer.h"
#include "util/base/exception.h"

TEST_CASE("advanceDuckDb approaches the target", "[core][audio][duck]")
{
    REQUIRE(FIFE::advanceDuckDb(0.0F, -12.0F, 0.5F, 1.0F, 1.0F) == Catch::Approx(-6.0F));
    REQUIRE(FIFE::advanceDuckDb(-6.0F, -12.0F, 0.5F, 1.0F, 1.0F) == Catch::Approx(-9.0F));
    REQUIRE(FIFE::advanceDuckDb(0.0F, -12.0F, 2.0F, 1.0F, 1.0F) == Catch::Approx(-12.0F));
    REQUIRE(FIFE::advanceDuckDb(-12.0F, 0.0F, 0.5F, 1.0F, 1.0F) == Catch::Approx(-6.0F));
    REQUIRE(FIFE::advanceDuckDb(0.0F, -12.0F, 0.5F, 0.0F, 1.0F) == Catch::Approx(-12.0F));
}

TEST_CASE("dbToLinear converts decibels", "[core][audio][duck]")
{
    REQUIRE(FIFE::dbToLinear(0.0F) == Catch::Approx(1.0F));
    REQUIRE(FIFE::dbToLinear(-6.0206F) == Catch::Approx(0.5F).margin(0.001F));
}

TEST_CASE("DuckMixer ducks while the source plays and releases afterwards", "[core][audio][duck]")
{
    FIFE::DuckMixer mixer;
    mixer.addRule("music", "speech", -12.0F, 0.5F, 1.0F);

    auto const playing = [](std::string const & group) {
        return group == "speech";
    };
    mixer.update(0.25F, playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(-6.0F));

    mixer.update(0.25F, playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(-9.0F));

    mixer.update(1.0F, [](std::string const &) {
        return false;
    });
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(0.0F));
}

TEST_CASE("DuckMixer uses the strongest of several rules", "[core][audio][duck]")
{
    FIFE::DuckMixer mixer;
    mixer.addRule("music", "speech", -6.0F, 0.0F, 0.0F);
    mixer.addRule("music", "battle", -12.0F, 0.0F, 0.0F);

    mixer.update(0.1F, [](std::string const &) {
        return true;
    });
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(-12.0F));
}

TEST_CASE("DuckMixer replaces duplicate rules and removes them", "[core][audio][duck]")
{
    FIFE::DuckMixer mixer;
    mixer.addRule("music", "speech", -6.0F, 0.0F, 0.0F);
    mixer.addRule("music", "speech", -12.0F, 0.0F, 0.0F);
    REQUIRE(mixer.ruleCount() == 1U);

    mixer.removeRule("music", "speech");
    REQUIRE(mixer.ruleCount() == 0U);
    REQUIRE(mixer.getGainDb("music") == 0.0F);
}

TEST_CASE("DuckMixer rejects non-finite rule arguments", "[core][audio][duck]")
{
    float const nan = std::numeric_limits<float>::quiet_NaN();

    FIFE::DuckMixer mixer;
    REQUIRE_THROWS_AS(mixer.addRule("music", "speech", nan, 0.1F, 0.1F), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(mixer.addRule("music", "speech", -6.0F, nan, 0.1F), FIFE::InvalidArgument);
    REQUIRE_THROWS_AS(mixer.addRule("music", "speech", -6.0F, 0.1F, nan), FIFE::InvalidArgument);
    REQUIRE(mixer.ruleCount() == 0U);
}

TEST_CASE("DuckMixer ignores non-positive or non-finite deltas", "[core][audio][duck]")
{
    FIFE::DuckMixer mixer;
    mixer.addRule("music", "speech", -12.0F, 1.0F, 1.0F);
    auto const playing = [](std::string const &) {
        return true;
    };

    mixer.update(std::numeric_limits<float>::quiet_NaN(), playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(0.0F));
    mixer.update(-1.0F, playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(0.0F));

    // A delta longer than the attack reaches the target exactly and stays there.
    mixer.update(10.0F, playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(-12.0F));
    mixer.update(10.0F, playing);
    REQUIRE(mixer.getGainDb("music") == Catch::Approx(-12.0F));
}
