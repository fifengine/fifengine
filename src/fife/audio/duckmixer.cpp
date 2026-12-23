// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "duckmixer.h"

// Standard C++ library includes
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

// FIFE includes
#include "util/base/exception.h"

namespace FIFE
{
    float advanceDuckDb(float currentDb, float targetDb, float deltaSeconds, float attackSeconds, float releaseSeconds)
    {
        if (!std::isfinite(deltaSeconds) || !std::isfinite(currentDb) || !std::isfinite(targetDb) ||
            (deltaSeconds <= 0.0F) || (currentDb == targetDb)) {
            return currentDb;
        }
        float const tau = (targetDb < currentDb) ? attackSeconds : releaseSeconds;
        if (tau <= 0.0F) {
            return targetDb;
        }
        float const alpha = std::min(1.0F, deltaSeconds / tau);
        return currentDb + ((targetDb - currentDb) * alpha);
    }

    float dbToLinear(float db)
    {
        return std::pow(10.0F, db / 20.0F);
    }

    void DuckMixer::addRule(
        std::string targetGroup, std::string sourceGroup, float amountDb, float attackSeconds, float releaseSeconds)
    {
        if (targetGroup.empty() || sourceGroup.empty()) {
            throw InvalidArgument("DuckMixer::addRule: group name is empty");
        }
        if (!std::isfinite(amountDb)) {
            throw InvalidArgument("DuckMixer::addRule: ducking amount must be finite");
        }
        if (amountDb > 0.0F) {
            throw InvalidArgument("DuckMixer::addRule: ducking amount must not be positive");
        }
        if (!std::isfinite(attackSeconds) || !std::isfinite(releaseSeconds)) {
            throw InvalidArgument("DuckMixer::addRule: attack and release must be finite");
        }
        if ((attackSeconds < 0.0F) || (releaseSeconds < 0.0F)) {
            throw InvalidArgument("DuckMixer::addRule: attack and release must not be negative");
        }

        auto const existing = std::ranges::find_if(m_rules, [&](DuckRule const & rule) {
            return (rule.targetGroup == targetGroup) && (rule.sourceGroup == sourceGroup);
        });
        if (existing != m_rules.end()) {
            existing->amountDb       = amountDb;
            existing->attackSeconds  = attackSeconds;
            existing->releaseSeconds = releaseSeconds;
            return;
        }

        m_rules.push_back(
            DuckRule{
                .targetGroup    = std::move(targetGroup),
                .sourceGroup    = std::move(sourceGroup),
                .amountDb       = amountDb,
                .attackSeconds  = attackSeconds,
                .releaseSeconds = releaseSeconds,
                .currentDb      = 0.0F,
            });
    }

    void DuckMixer::removeRule(std::string const & targetGroup, std::string const & sourceGroup)
    {
        std::erase_if(m_rules, [&](DuckRule const & rule) {
            return (rule.targetGroup == targetGroup) && (rule.sourceGroup == sourceGroup);
        });
    }

    void DuckMixer::clear()
    {
        m_rules.clear();
    }

    void DuckMixer::update(float deltaSeconds, std::function<bool(std::string const &)> const & isGroupPlaying)
    {
        for (auto& rule : m_rules) {
            float const target = isGroupPlaying(rule.sourceGroup) ? rule.amountDb : 0.0F;
            rule.currentDb =
                advanceDuckDb(rule.currentDb, target, deltaSeconds, rule.attackSeconds, rule.releaseSeconds);
        }
    }

    float DuckMixer::getGainDb(std::string const & group) const
    {
        float gainDb = 0.0F;
        for (auto const & rule : m_rules) {
            if (rule.targetGroup == group) {
                gainDb = std::min(gainDb, rule.currentDb);
            }
        }
        return gainDb;
    }

    float DuckMixer::getGainMultiplier(std::string const & group) const
    {
        return dbToLinear(getGainDb(group));
    }

    bool DuckMixer::hasRule(std::string const & targetGroup, std::string const & sourceGroup) const
    {
        return std::ranges::any_of(m_rules, [&](DuckRule const & rule) {
            return (rule.targetGroup == targetGroup) && (rule.sourceGroup == sourceGroup);
        });
    }

    size_t DuckMixer::ruleCount() const
    {
        return m_rules.size();
    }
} // namespace FIFE
