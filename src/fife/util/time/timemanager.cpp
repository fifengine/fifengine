// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "timemanager.h"

// Standard C++ library includes
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <limits>
#include <vector>

// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include "sdltimecompat.h"
#include "timeevent.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
        uint64_t const UNDEFINED_TIME_DELTA = 999999;

        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_UTIL);
            return log;
        }
    } // namespace

    TimeManager::TimeManager() : m_current_time(0), m_time_delta(UNDEFINED_TIME_DELTA), m_average_frame_time(0)
    {
    }

    TimeManager::~TimeManager() = default;

    void TimeManager::update()
    {
        // if first update...
        double avg_multiplier = 0.985;
        if (m_current_time == 0) {
            m_current_time = getTicks64();
            avg_multiplier = 0;
            m_time_delta   = 0;
        } else {
            m_time_delta   = m_current_time;
            m_current_time = getTicks64();
            m_time_delta   = m_current_time - m_time_delta;
        }
        m_average_frame_time =
            (m_average_frame_time * avg_multiplier) + (static_cast<double>(m_time_delta) * (1.0 - avg_multiplier));

        // Update live events.
        //
        // Iterate by index with a captured count so registerEvent() during
        // a callback (which may reallocate the vector) does not invalidate
        // iteration, and unregisterEvent() / destruction (which nulls slots)
        // is safe. Events registered during this tick are updated next tick.
        size_t const count = m_events_list.size();
        for (size_t i = 0; i < count; ++i) {
            TimeEvent* event = m_events_list.at(i);
            if (event != nullptr) {
                event->managerUpdateEvent64(m_current_time);
            }
        }

        // Remove dead events
        auto it = std::ranges::remove(m_events_list, static_cast<TimeEvent*>(nullptr)).begin();
        m_events_list.erase(it, m_events_list.end());
    }

    void TimeManager::registerEvent(TimeEvent* event)
    {
        // Register.
        m_events_list.push_back(event);
    }

    void TimeManager::unregisterEvent(TimeEvent* event)
    {
        // Unregister.
        auto it = std::ranges::find_if(m_events_list, [event](TimeEvent const * e) {
            return e == event;
        });
        if (it != m_events_list.end()) {
            *it = nullptr;
            return;
        }
    }

    uint64_t TimeManager::now64() const
    {
        return m_current_time;
    }

    uint64_t TimeManager::getTimeDelta64() const
    {
        return m_time_delta;
    }

    uint64_t TimeManager::getTicks64() const
    {
        return SDL_GetTicks();
    }

    void TimeManager::sleep64(uint64_t ms) const
    {
        while (ms > std::numeric_limits<Uint32>::max()) {
            SDL_Delay(std::numeric_limits<Uint32>::max());
            ms -= std::numeric_limits<Uint32>::max();
        }

        SDL_Delay(static_cast<Uint32>(ms));
    }

    double TimeManager::getAverageFrameTime() const
    {
        return m_average_frame_time;
    }

    /* static */ void TimeManager::printStatistics()
    {
        // FL_LOG(_log(), std::format("Timers: {}", m_events_list.size()));
    }

} // namespace FIFE
