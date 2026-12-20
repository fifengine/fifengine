// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "crossfadeplayer.h"

// Standard C++ library includes
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

// FIFE includes
#include "audio/soundemitter.h"
#include "audio/soundmanager.h"
#include "util/base/exception.h"
#include "util/time/timemanager.h"

namespace FIFE
{
    namespace
    {
        [[nodiscard]] float clamp01(float value)
        {
            return std::clamp(value, 0.0F, 1.0F);
        }
    } // namespace

    float equalPowerOut(float t)
    {
        t = clamp01(t);
        return (t >= 1.0F) ? 0.0F : std::cos(t * std::numbers::pi_v<float> / 2.0F);
    }

    float equalPowerIn(float t)
    {
        t = clamp01(t);
        return (t <= 0.0F) ? 0.0F : std::sin(t * std::numbers::pi_v<float> / 2.0F);
    }

    CrossfadePlayer::CrossfadePlayer(SoundManager* manager, std::string bus) : m_manager(manager), m_bus(std::move(bus))
    {
        if (m_manager == nullptr) {
            throw InvalidArgument("CrossfadePlayer: sound manager is null");
        }
    }

    CrossfadePlayer::~CrossfadePlayer()
    {
        releaseDeck(0);
        releaseDeck(1);
    }

    void CrossfadePlayer::play(SoundClipPtr const & clip, float fadeSeconds, bool loop)
    {
        play(std::vector<SoundClipPtr>{clip}, fadeSeconds, loop);
    }

    void CrossfadePlayer::play(std::vector<SoundClipPtr> const & clips, float fadeSeconds, bool loop)
    {
        uint32_t const incoming = (m_activeDeck == 0) ? 1U : 0U;
        playOnDeck(incoming, clips, fadeSeconds, loop);
    }

    void CrossfadePlayer::playOnDeck(
        uint32_t deck, std::vector<SoundClipPtr> const & clips, float fadeSeconds, bool loop)
    {
        if (!m_manager->isActive()) {
            return;
        }
        if (deck > 1) {
            throw InvalidArgument("CrossfadePlayer::playOnDeck: invalid deck");
        }
        if (clips.empty()) {
            throw InvalidArgument("CrossfadePlayer::playOnDeck: no clips");
        }
        settleFade();

        float const fade   = (fadeSeconds < 0.0F) ? m_fadeSeconds : fadeSeconds;
        bool const restart = std::cmp_equal(m_activeDeck, deck);
        if (restart) {
            stopDeckPlayback(deck);
            m_activeDeck = -1;
        }

        startDeck(deck, clips, loop);
        if (restart && (fade > 0.0F)) {
            m_decks.at(deck).gain = 0.0F;
            beginFadeIn(deck, fade);
        } else {
            beginFade(deck, fade);
        }
    }

    void CrossfadePlayer::prepareDeck(uint32_t deck)
    {
        if (deck > 1) {
            throw InvalidArgument("CrossfadePlayer::prepareDeck: invalid deck");
        }
        m_pending.at(deck).clear();
    }

    void CrossfadePlayer::addClipToDeck(uint32_t deck, SoundClipPtr const & clip)
    {
        if (deck > 1) {
            throw InvalidArgument("CrossfadePlayer::addClipToDeck: invalid deck");
        }
        if (!clip) {
            throw InvalidArgument("CrossfadePlayer::addClipToDeck: sound clip is null");
        }
        m_pending.at(deck).push_back(clip);
    }

    void CrossfadePlayer::playDeck(uint32_t deck, float fadeSeconds, bool loop)
    {
        if (deck > 1) {
            throw InvalidArgument("CrossfadePlayer::playDeck: invalid deck");
        }
        playOnDeck(deck, m_pending.at(deck), fadeSeconds, loop);
    }

    void CrossfadePlayer::stop(float fadeSeconds)
    {
        if (!m_manager->isActive()) {
            return;
        }
        if (m_activeDeck == -1) {
            m_fading   = false;
            m_stopping = false;
            return;
        }
        if (fadeSeconds <= 0.0F) {
            stopDeckPlayback(0);
            stopDeckPlayback(1);
            m_activeDeck = -1;
            m_fading     = false;
            m_stopping   = false;
            return;
        }
        settleFade();

        m_fading                           = true;
        m_stopping                         = true;
        m_outgoingDeck                     = static_cast<uint32_t>(m_activeDeck);
        m_fadeStartMs                      = TimeManager::instance()->now64();
        m_fadeDurationMs                   = static_cast<uint64_t>(fadeSeconds * 1000.0F);
        m_fadeFromGains.at(m_outgoingDeck) = m_decks.at(m_outgoingDeck).gain;
    }

    void CrossfadePlayer::update()
    {
        if (!m_manager->isActive()) {
            return;
        }

        if (m_fading) {
            uint64_t const now     = TimeManager::instance()->now64();
            uint64_t const elapsed = now - m_fadeStartMs;
            float const t = (m_fadeDurationMs == 0) ?
                                1.0F :
                                std::min(1.0F, static_cast<float>(elapsed) / static_cast<float>(m_fadeDurationMs));

            if (m_stopping) {
                m_decks.at(m_outgoingDeck).gain = m_fadeFromGains.at(m_outgoingDeck) * equalPowerOut(t);
            } else {
                m_decks.at(m_incomingDeck).gain =
                    m_fadeFromGains.at(m_incomingDeck) +
                    ((m_fadeToGains.at(m_incomingDeck) - m_fadeFromGains.at(m_incomingDeck)) * equalPowerIn(t));
                if (m_fadeHasOutgoing) {
                    m_decks.at(m_outgoingDeck).gain = m_fadeFromGains.at(m_outgoingDeck) * equalPowerOut(t);
                }
            }
            applyGains();

            if (t >= 1.0F) {
                if (m_stopping) {
                    finishStop();
                } else {
                    finishFade();
                }
            }
            return;
        }

        if (m_activeDeck != -1) {
            Deck& deck = m_decks.at(static_cast<uint32_t>(m_activeDeck));
            bool const finished =
                !deck.emitters.empty() && std::ranges::all_of(deck.emitters, [](SoundEmitter* emitter) {
                    return (emitter == nullptr) || emitter->isFinished();
                });
            if (finished) {
                stopDeckPlayback(static_cast<uint32_t>(m_activeDeck));
                m_activeDeck = -1;
            }
        }
    }

    void CrossfadePlayer::setFadeSeconds(float seconds)
    {
        m_fadeSeconds = std::max(0.0F, seconds);
    }

    float CrossfadePlayer::getFadeSeconds() const
    {
        return m_fadeSeconds;
    }

    int32_t CrossfadePlayer::getActiveDeck() const
    {
        return m_activeDeck;
    }

    std::vector<SoundEmitter*> const & CrossfadePlayer::getDeckEmitters(uint32_t deck) const
    {
        return m_decks.at(deck).emitters;
    }

    uint32_t CrossfadePlayer::getDeckEmitterCount(uint32_t deck) const
    {
        return static_cast<uint32_t>(m_decks.at(deck).emitters.size());
    }

    SoundEmitter* CrossfadePlayer::getDeckEmitter(uint32_t deck, uint32_t index) const
    {
        return m_decks.at(deck).emitters.at(index);
    }

    float CrossfadePlayer::getDeckGain(uint32_t deck) const
    {
        return m_decks.at(deck).gain;
    }

    void CrossfadePlayer::setDeckGain(uint32_t deck, float gain)
    {
        if (deck > 1) {
            throw InvalidArgument("CrossfadePlayer::setDeckGain: invalid deck");
        }
        m_fading              = false;
        m_stopping            = false;
        m_decks.at(deck).gain = std::clamp(gain, 0.0F, 1.0F);
        applyGains();
    }

    bool CrossfadePlayer::isPlaying() const
    {
        if (m_activeDeck == -1) {
            return false;
        }
        if (m_fading) {
            return true;
        }
        Deck const & deck = m_decks.at(static_cast<uint32_t>(m_activeDeck));
        return std::ranges::any_of(deck.emitters, [](SoundEmitter* emitter) {
            return (emitter != nullptr) && !emitter->isFinished();
        });
    }

    void CrossfadePlayer::ensureEmitters(Deck& deck, size_t count)
    {
        while (deck.emitters.size() < count) {
            deck.emitters.push_back(m_manager->createEmitter());
        }
        while (deck.emitters.size() > count) {
            SoundEmitter const * emitter = deck.emitters.back();
            deck.emitters.pop_back();
            if (emitter != nullptr) {
                m_manager->releaseEmitter(emitter->getId());
            }
        }
    }

    void CrossfadePlayer::startDeck(uint32_t deckIndex, std::vector<SoundClipPtr> const & clips, bool loop)
    {
        if (clips.empty()) {
            throw InvalidArgument("CrossfadePlayer::startDeck: no clips");
        }
        Deck& deck = m_decks.at(deckIndex);
        ensureEmitters(deck, clips.size());
        deck.gain = 0.0F;

        for (size_t i = 0; i < clips.size(); ++i) {
            if (!clips.at(i)) {
                throw InvalidArgument("CrossfadePlayer::startDeck: sound clip is null");
            }
            SoundEmitter* emitter = deck.emitters.at(i);
            emitter->reset();
            emitter->setLooping(loop);
            emitter->setSoundClip(clips.at(i));
            emitter->setGroup(m_bus);
            emitter->setGain(deck.gain);
        }
        m_manager->playSynchronized(deck.emitters);
        deck.active = true;
    }

    void CrossfadePlayer::stopDeckPlayback(uint32_t deckIndex)
    {
        Deck& deck = m_decks.at(deckIndex);
        for (auto* emitter : deck.emitters) {
            if (emitter != nullptr) {
                emitter->setGain(0.0F);
                emitter->stop();
            }
        }
        deck.active = false;
        deck.gain   = 0.0F;
    }

    void CrossfadePlayer::releaseDeck(uint32_t deckIndex)
    {
        Deck& deck = m_decks.at(deckIndex);
        for (auto* emitter : deck.emitters) {
            if (emitter != nullptr) {
                m_manager->releaseEmitter(emitter->getId());
            }
        }
        deck.emitters.clear();
        deck.active = false;
        deck.gain   = 0.0F;
    }

    void CrossfadePlayer::beginFade(uint32_t incoming, float fadeSeconds)
    {
        bool const hasOutgoing = (m_activeDeck != -1) && std::cmp_not_equal(m_activeDeck, incoming);

        if (!hasOutgoing || (fadeSeconds <= 0.0F)) {
            m_fading                  = false;
            m_stopping                = false;
            m_fadeHasOutgoing         = false;
            m_decks.at(incoming).gain = 1.0F;
            if (hasOutgoing) {
                stopDeckPlayback(static_cast<uint32_t>(m_activeDeck));
            }
            m_activeDeck = static_cast<int32_t>(incoming);
            applyGains();
            return;
        }

        m_fading                           = true;
        m_stopping                         = false;
        m_fadeHasOutgoing                  = true;
        m_incomingDeck                     = incoming;
        m_outgoingDeck                     = static_cast<uint32_t>(m_activeDeck);
        m_fadeStartMs                      = TimeManager::instance()->now64();
        m_fadeDurationMs                   = static_cast<uint64_t>(fadeSeconds * 1000.0F);
        m_fadeFromGains.at(m_incomingDeck) = m_decks.at(m_incomingDeck).gain;
        m_fadeFromGains.at(m_outgoingDeck) = m_decks.at(m_outgoingDeck).gain;
        m_fadeToGains.at(m_incomingDeck)   = 1.0F;
        m_fadeToGains.at(m_outgoingDeck)   = 0.0F;
        m_activeDeck                       = static_cast<int32_t>(incoming);
        applyGains();
    }

    void CrossfadePlayer::beginFadeIn(uint32_t incoming, float fadeSeconds)
    {
        m_fading                     = true;
        m_stopping                   = false;
        m_fadeHasOutgoing            = false;
        m_incomingDeck               = incoming;
        m_fadeStartMs                = TimeManager::instance()->now64();
        m_fadeDurationMs             = static_cast<uint64_t>(fadeSeconds * 1000.0F);
        m_fadeFromGains.at(incoming) = 0.0F;
        m_fadeToGains.at(incoming)   = 1.0F;
        m_activeDeck                 = static_cast<int32_t>(incoming);
        applyGains();
    }

    void CrossfadePlayer::settleFade()
    {
        if (!m_fading) {
            return;
        }
        if (m_stopping) {
            finishStop();
        } else {
            finishFade();
        }
    }

    void CrossfadePlayer::finishFade()
    {
        m_decks.at(m_incomingDeck).gain = 1.0F;
        if (m_fadeHasOutgoing) {
            m_decks.at(m_outgoingDeck).gain = 0.0F;
        }
        applyGains();
        if (m_fadeHasOutgoing) {
            stopDeckPlayback(m_outgoingDeck);
        }
        m_fading          = false;
        m_stopping        = false;
        m_fadeHasOutgoing = false;
        m_activeDeck      = static_cast<int32_t>(m_incomingDeck);
    }

    void CrossfadePlayer::finishStop()
    {
        stopDeckPlayback(m_outgoingDeck);
        m_activeDeck = -1;
        m_fading     = false;
        m_stopping   = false;
    }

    void CrossfadePlayer::applyGains()
    {
        for (auto& deck : m_decks) {
            for (auto* emitter : deck.emitters) {
                if (emitter != nullptr) {
                    emitter->setGain(deck.gain);
                }
            }
        }
    }
} // namespace FIFE
