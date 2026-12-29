// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstdint>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "loaders/native/map/percentdonelistener.h"

namespace
{
    class SelfRemovingListener : public FIFE::PercentDoneListener
    {
        public:
            explicit SelfRemovingListener(FIFE::PercentDoneCallback* callback) : m_callback(callback)
            {
            }

            void OnEvent(unsigned int percentDone) override
            {
                m_events.push_back(percentDone);
                if (m_callback != nullptr) {
                    m_callback->removeListener(this);
                    m_callback = nullptr;
                }
            }

            std::vector<unsigned int> m_events;
            FIFE::PercentDoneCallback* m_callback;
    };

    class RecordingListener : public FIFE::PercentDoneListener
    {
        public:
            void OnEvent(unsigned int percentDone) override
            {
                m_events.push_back(percentDone);
            }

            std::vector<unsigned int> m_events;
    };
} // namespace

TEST_CASE("PercentDoneCallback self-removal during dispatch is safe", "[percentdone]")
{
    FIFE::PercentDoneCallback callback;
    SelfRemovingListener self(&callback);
    RecordingListener other;

    callback.addListener(&self);
    callback.addListener(&other);
    callback.setTotalNumberOfElements(10);
    callback.setPercentDoneInterval(100);

    // First increment fires the 0% start event; the self-removing listener
    // removes itself during dispatch. The other listener must still receive it.
    callback.incrementCount();

    REQUIRE(self.m_events.size() == 1);
    REQUIRE(self.m_events[0] == 0);
    REQUIRE(other.m_events.size() == 1);
    REQUIRE(other.m_events[0] == 0);

    // After self-removal, only the other listener should receive further events.
    callback.reset();

    REQUIRE(self.m_events.size() == 1);
    REQUIRE(other.m_events.size() == 2);
    REQUIRE(other.m_events[1] == 0);
}
