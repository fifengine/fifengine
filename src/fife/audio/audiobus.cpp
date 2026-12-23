// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "audiobus.h"

// Standard C++ library includes
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

// FIFE includes
#include "util/base/exception.h"

namespace FIFE
{
    AudioBus::AudioBus(std::string name) : m_name(std::move(name))
    {
    }

    std::string const & AudioBus::getName() const
    {
        return m_name;
    }

    void AudioBus::setGain(float gain)
    {
        if (!std::isfinite(gain)) {
            throw InvalidArgument("AudioBus::setGain: gain must be finite");
        }
        m_fading = false;
        m_gain   = std::max(0.0F, gain);
    }

    float AudioBus::getGain() const
    {
        return m_gain;
    }

    void AudioBus::setGainDb(float gainDb)
    {
        if (!std::isfinite(gainDb)) {
            throw InvalidArgument("AudioBus::setGainDb: gain in dB must be finite");
        }
        setGain(std::pow(10.0F, gainDb / 20.0F));
    }

    float AudioBus::getGainDb() const
    {
        if (m_gain <= 0.0F) {
            return -std::numeric_limits<float>::infinity();
        }
        return 20.0F * std::log10(m_gain);
    }

    void AudioBus::setMuted(bool muted)
    {
        m_muted = muted;
    }

    bool AudioBus::isMuted() const
    {
        return m_muted;
    }

    void AudioBus::fadeTo(float gain, float seconds)
    {
        if (!std::isfinite(gain) || !std::isfinite(seconds)) {
            throw InvalidArgument("AudioBus::fadeTo: gain and seconds must be finite");
        }
        float const target = std::max(0.0F, gain);
        if (seconds <= 0.0F) {
            setGain(target);
            return;
        }

        m_fading            = true;
        m_fadeStartGain     = m_gain;
        m_fadeTargetGain    = target;
        m_fadeElapsedMs     = 0;
        double const millis = static_cast<double>(seconds) * 1000.0;
        m_fadeDurationMs    = (millis >= static_cast<double>(std::numeric_limits<uint64_t>::max())) ?
                                  std::numeric_limits<uint64_t>::max() :
                                  static_cast<uint64_t>(millis);
    }

    bool AudioBus::isFading() const
    {
        return m_fading;
    }

    float AudioBus::getCurrentGain() const
    {
        return m_muted ? 0.0F : m_gain;
    }

    void AudioBus::update(uint64_t deltaMs)
    {
        if (!m_fading) {
            return;
        }

        m_fadeElapsedMs = (deltaMs > (std::numeric_limits<uint64_t>::max() - m_fadeElapsedMs)) ?
                              std::numeric_limits<uint64_t>::max() :
                              m_fadeElapsedMs + deltaMs;
        if (m_fadeElapsedMs >= m_fadeDurationMs) {
            m_gain   = m_fadeTargetGain;
            m_fading = false;
            return;
        }

        float const progress = static_cast<float>(m_fadeElapsedMs) / static_cast<float>(m_fadeDurationMs);
        m_gain               = m_fadeStartGain + ((m_fadeTargetGain - m_fadeStartGain) * progress);
    }
} // namespace FIFE
