// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// 3rd party library includes
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "audio/crossfadeplayer.h"
#include "audio/soundclip.h"
#include "audio/soundclipmanager.h"
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "fixture.h"

namespace
{
    FIFE::SoundClipPtr makeClip(FIFE::SoundClipManager& manager, std::string const & name)
    {
        std::vector<uint8_t> const pcm(static_cast<std::size_t>(4410) * 2, 0);
        return manager.loadFromMemory(
            name, pcm.data(), pcm.size(), FIFE::MemoryAudioFormat::MEMORY_AUDIO_PCM_S16LE, 44100, false);
    }
} // namespace

TEST_CASE("equal-power gains preserve power", "[core][audio][crossfade]")
{
    REQUIRE(FIFE::equalPowerOut(0.0F) == Catch::Approx(1.0F));
    REQUIRE(FIFE::equalPowerIn(0.0F) == Catch::Approx(0.0F));
    REQUIRE(FIFE::equalPowerOut(0.5F) == Catch::Approx(0.7071F).margin(0.001F));
    REQUIRE(FIFE::equalPowerIn(0.5F) == Catch::Approx(0.7071F).margin(0.001F));
    REQUIRE(FIFE::equalPowerOut(1.0F) == Catch::Approx(0.0F));
    REQUIRE(FIFE::equalPowerIn(1.0F) == Catch::Approx(1.0F));
}

TEST_CASE("CrossfadePlayer alternates decks", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();
    REQUIRE(soundmanager.isActive());

    FIFE::SoundClipManager clips;
    auto const first  = makeClip(clips, "crossfade-1");
    auto const second = makeClip(clips, "crossfade-2");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    REQUIRE(player.getActiveDeck() == -1);
    REQUIRE_FALSE(player.isPlaying());

    player.play(first, 0.0F);
    REQUIRE(player.getActiveDeck() == 0);
    REQUIRE(player.getDeckGain(0) == Catch::Approx(1.0F));
    REQUIRE(player.isPlaying());

    player.play(second, 0.0F);
    REQUIRE(player.getActiveDeck() == 1);
    REQUIRE(player.getDeckGain(1) == Catch::Approx(1.0F));
    REQUIRE(player.getDeckGain(0) == Catch::Approx(0.0F));

    player.stop(0.0F);
    REQUIRE(player.getActiveDeck() == -1);
    REQUIRE_FALSE(player.isPlaying());
}

TEST_CASE("CrossfadePlayer finishes a running fade before starting a new one", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const first  = makeClip(clips, "fade-1");
    auto const second = makeClip(clips, "fade-2");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.play(first, 0.0F);
    player.play(second, 10.0F); // a fade to deck 1 is now running
    player.play(first, 0.0F);   // must finish it, then switch back to deck 0

    REQUIRE(player.getActiveDeck() == 0);
    REQUIRE(player.getDeckGain(0) == Catch::Approx(1.0F));
    REQUIRE(player.getDeckGain(1) == Catch::Approx(0.0F));
}

TEST_CASE("CrossfadePlayer is inert without audio", "[core][audio][crossfade]")
{
    FIFE::SoundManager soundmanager; // not initialised
    FIFE::CrossfadePlayer player(&soundmanager, "music");

    player.play(std::make_shared<FIFE::SoundClip>(), 0.0F);
    REQUIRE(player.getActiveDeck() == -1);
}

TEST_CASE("CrossfadePlayer releases its emitters on destruction", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const clip = makeClip(clips, "release-deck");

    {
        FIFE::CrossfadePlayer player(&soundmanager, "music");
        player.play(clip, 0.0F);
        REQUIRE(soundmanager.getEmitter(0) != nullptr);
    }
    REQUIRE(soundmanager.getEmitter(0) == nullptr);
}

TEST_CASE("CrossfadePlayer starts a multi-stem deck together", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const base  = makeClip(clips, "stem-base");
    auto const drums = makeClip(clips, "stem-drums");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.play({base, drums}, 0.0F);

    REQUIRE(player.getActiveDeck() == 0);
    REQUIRE(player.getDeckEmitters(0).size() == 2U);
    REQUIRE_FALSE(player.getDeckEmitters(0).at(0)->isLooping());
    REQUIRE(player.getDeckEmitterCount(0) == 2U);
    REQUIRE(player.getDeckEmitter(0, 0) != nullptr);
}

TEST_CASE("CrossfadePlayer can target a deck and loop", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const clip = makeClip(clips, "deck-target");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.playOnDeck(1, {clip}, 0.0F, true);

    REQUIRE(player.getActiveDeck() == 1);
    REQUIRE(player.getDeckEmitters(1).size() == 1U);
    REQUIRE(player.getDeckEmitters(1).at(0)->isLooping());
}

TEST_CASE("CrossfadePlayer prepares a deck from single clips", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const first  = makeClip(clips, "prepare-1");
    auto const second = makeClip(clips, "prepare-2");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.prepareDeck(0);
    player.addClipToDeck(0, first);
    player.addClipToDeck(0, second);
    player.playDeck(0, 0.0F);

    REQUIRE(player.getActiveDeck() == 0);
    REQUIRE(player.getDeckEmitters(0).size() == 2U);
}

TEST_CASE("CrossfadePlayer starts the incoming deck silent", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const first  = makeClip(clips, "incoming-1");
    auto const second = makeClip(clips, "incoming-2");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.play(first, 0.0F);
    player.play(second, 10.0F);

    REQUIRE(player.getDeckEmitters(1).at(0)->getGain() == Catch::Approx(0.0F));
    REQUIRE(player.getDeckEmitters(0).at(0)->getGain() == Catch::Approx(1.0F));
}

TEST_CASE("CrossfadePlayer exposes manual deck gains", "[core][audio][crossfade]")
{
    TestFixture const _init;

    FIFE::SoundManager soundmanager;
    soundmanager.init();

    FIFE::SoundClipManager clips;
    auto const first  = makeClip(clips, "manual-1");
    auto const second = makeClip(clips, "manual-2");

    FIFE::CrossfadePlayer player(&soundmanager, "music");
    player.play(first, 0.0F);
    player.play(second, 0.0F);

    player.setDeckGain(0, 0.25F);
    REQUIRE(player.getDeckGain(0) == Catch::Approx(0.25F));
    REQUIRE(player.getDeckEmitters(0).at(0)->getGain() == Catch::Approx(0.25F));

    player.setDeckGain(1, 2.0F);
    REQUIRE(player.getDeckGain(1) == Catch::Approx(1.0F));

    player.setDeckGain(1, -1.0F);
    REQUIRE(player.getDeckGain(1) == Catch::Approx(0.0F));
}
