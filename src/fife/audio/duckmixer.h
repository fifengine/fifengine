// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_DUCKMIXER_H
#define FIFE_DUCKMIXER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <functional>
#include <string>
#include <vector>

namespace FIFE
{
    /** One ducking rule: while sourceGroup plays, targetGroup is attenuated.
     */
    struct FIFE_API DuckRule
    {
            std::string targetGroup;
            std::string sourceGroup;
            float amountDb{-12.0F};
            float attackSeconds{0.1F};
            float releaseSeconds{1.0F};
            float currentDb{0.0F};
    };

    /** Advances a ducking gain towards a target using a one-pole approach.
     *
     * @return The new gain in dB.
     */
    FIFE_API float advanceDuckDb(
        float currentDb, float targetDb, float deltaSeconds, float attackSeconds, float releaseSeconds);

    /** Converts a gain in dB to a linear multiplier.
     */
    FIFE_API float dbToLinear(float db);

    /** Computes per-group ducking gains from a set of rules.
     *
     * When several rules target the same group, the strongest attenuation wins.
     */
    class FIFE_API DuckMixer
    {
        public:
            /** Adds or replaces a rule.
             *
             * @throws InvalidArgument for empty group names, non-finite values,
             *         positive amountDb, or negative attack/release times.
             */
            void addRule(
                std::string targetGroup,
                std::string sourceGroup,
                float amountDb,
                float attackSeconds,
                float releaseSeconds);

            /** Removes a rule. */
            void removeRule(std::string const & targetGroup, std::string const & sourceGroup);

            /** Removes all rules. */
            void clear();

            /** Advances all rules by deltaSeconds.
             *
             * @param isGroupPlaying Reports whether a group currently has an active sound.
             */
            void update(float deltaSeconds, std::function<bool(std::string const &)> const & isGroupPlaying);

            /** Returns the applied gain in dB for a group (0 when no rule targets it). */
            float getGainDb(std::string const & group) const;

            /** Returns the applied linear gain multiplier for a group. */
            float getGainMultiplier(std::string const & group) const;

            bool hasRule(std::string const & targetGroup, std::string const & sourceGroup) const;
            size_t ruleCount() const;

        private:
            std::vector<DuckRule> m_rules;
    };
} // namespace FIFE

#endif
