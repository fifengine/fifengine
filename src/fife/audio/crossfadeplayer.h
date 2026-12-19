// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_CROSSFADEPLAYER_H
#define FIFE_CROSSFADEPLAYER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// FIFE includes
#include "audio/soundclip.h"

namespace FIFE
{
    class SoundEmitter;
    class SoundManager;

    /** Equal-power crossfade curves.
     *
     * t is clamped to [0, 1]. At t=0.5 both gains are about 0.707 so the
     * perceived loudness stays constant across the fade.
     */
    FIFE_API float equalPowerOut(float t);
    FIFE_API float equalPowerIn(float t);

    /** Plays one music cue across two decks and crossfades between them.
     *
     * A deck owns a set of emitters that always start together. The player
     * owns its deck emitters and releases them on destruction; the
     * SoundManager must outlive the player.
     */
    class FIFE_API CrossfadePlayer
    {
        public:
            explicit CrossfadePlayer(SoundManager* manager, std::string bus = "music");
            ~CrossfadePlayer();

            CrossfadePlayer(CrossfadePlayer const &)            = delete;
            CrossfadePlayer& operator=(CrossfadePlayer const &) = delete;

            /** Plays a clip on the idle deck.
             *
             * @param fadeSeconds Negative values use the default set by setFadeSeconds().
             */
            void play(SoundClipPtr const & clip, float fadeSeconds, bool loop = false);

            /** Plays a set of synchronized stems on the idle deck. */
            void play(std::vector<SoundClipPtr> const & clips, float fadeSeconds, bool loop = false);

            /** Plays on a specific deck (0 or 1).
             *
             * If the deck is idle it crossfades from the active deck. If it is
             * already active it restarts with a self fade.
             */
            void playOnDeck(
                uint32_t deck, std::vector<SoundClipPtr> const & clips, float fadeSeconds, bool loop = false);

            /** Clears the pending clip list of a deck. */
            void prepareDeck(uint32_t deck);

            /** Appends a clip to a deck's pending list. */
            void addClipToDeck(uint32_t deck, SoundClipPtr const & clip);

            /** Plays the pending clip list of a deck. */
            void playDeck(uint32_t deck, float fadeSeconds, bool loop = false);

            /** Stops the active deck.
             *
             * @param fadeSeconds 0 stops immediately.
             */
            void stop(float fadeSeconds = 0.0F);

            /** Advances fades and detects finished decks. Call once per frame. */
            void update();

            void setFadeSeconds(float seconds);
            float getFadeSeconds() const;

            /** Returns the active deck, or -1 when idle. */
            int32_t getActiveDeck() const;
            std::vector<SoundEmitter*> const & getDeckEmitters(uint32_t deck) const;
            uint32_t getDeckEmitterCount(uint32_t deck) const;
            SoundEmitter* getDeckEmitter(uint32_t deck, uint32_t index) const;
            float getDeckGain(uint32_t deck) const;

            /** Manually sets a deck gain (0..1) and cancels a running fade. */
            void setDeckGain(uint32_t deck, float gain);

            bool isPlaying() const;

        private:
            struct Deck
            {
                    std::vector<SoundEmitter*> emitters;
                    float gain{0.0F};
                    bool active{false};
            };

            void ensureEmitters(Deck& deck, size_t count);
            void startDeck(uint32_t deckIndex, std::vector<SoundClipPtr> const & clips, bool loop);
            void stopDeckPlayback(uint32_t deckIndex);
            void releaseDeck(uint32_t deckIndex);
            void beginFade(uint32_t incoming, float fadeSeconds);
            void beginFadeIn(uint32_t incoming, float fadeSeconds);
            void settleFade();
            void finishFade();
            void finishStop();
            void applyGains();

            SoundManager* m_manager;
            std::string m_bus;
            std::array<Deck, 2> m_decks;
            int32_t m_activeDeck{-1};
            bool m_fading{false};
            bool m_stopping{false};
            uint32_t m_incomingDeck{0};
            uint32_t m_outgoingDeck{0};
            uint64_t m_fadeStartMs{0};
            uint64_t m_fadeDurationMs{0};
            float m_fadeSeconds{2.0F};
            bool m_fadeHasOutgoing{false};
            std::array<float, 2> m_fadeFromGains{0.0F, 0.0F};
            std::array<float, 2> m_fadeToGains{0.0F, 0.0F};
            std::array<std::vector<SoundClipPtr>, 2> m_pending;
    };
} // namespace FIFE

#endif
