// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_AUDIOBUS_H
#define FIFE_AUDIOBUS_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <string>

namespace FIFE
{
    /** A named mix bus.
     *
     * The bus applies a gain multiplier to the emitters of the group with the
     * same name. Gain changes can be faded over time; update() consumes
     * elapsed milliseconds, not an absolute clock.
     */
    class FIFE_API AudioBus
    {
        public:
            explicit AudioBus(std::string name);

            AudioBus(AudioBus const &)            = delete;
            AudioBus& operator=(AudioBus const &) = delete;

            ~AudioBus() = default;

            std::string const & getName() const;

            /** Sets the base gain. Negative values clamp to 0.
             * @throws InvalidArgument if gain is not finite.
             */
            void setGain(float gain);
            float getGain() const;
            /** Sets the base gain from decibels.
             * @throws InvalidArgument if gainDb is not finite.
             */
            void setGainDb(float gainDb);
            float getGainDb() const;

            void setMuted(bool muted);
            bool isMuted() const;

            /** Fades to the given gain over the given time.
             * @throws InvalidArgument if gain or seconds is not finite.
             */
            void fadeTo(float gain, float seconds);
            bool isFading() const;

            float getCurrentGain() const;

            /** Advances a running fade.
             *
             * @param deltaMs Milliseconds elapsed since the previous update.
             */
            void update(uint64_t deltaMs);

        private:
            std::string m_name;
            float m_gain{1.0F};
            bool m_muted{false};
            bool m_fading{false};
            float m_fadeStartGain{1.0F};
            float m_fadeTargetGain{1.0F};
            uint64_t m_fadeElapsedMs{0};
            uint64_t m_fadeDurationMs{0};
    };
} // namespace FIFE

#endif
