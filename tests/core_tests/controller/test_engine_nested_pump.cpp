// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "controller/engine.h"
#include "util/time/timeevent.h"
#include "util/time/timemanager.h"
#include <catch2/catch_test_macros.hpp> // NOLINT(build/include_alpha)
namespace
{
    class ProbeEvent : public FIFE::TimeEvent
    {
        public:
            explicit ProbeEvent(int32_t period = 0) : FIFE::TimeEvent(period)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                ++calls;
            }

            int calls = 0;
    };

    class NestedPumpEvent : public FIFE::TimeEvent
    {
        public:
            explicit NestedPumpEvent(FIFE::Engine* engine, int32_t period = 0) :
                FIFE::TimeEvent(period), m_engine(engine)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                if (++calls == 1) {
                    // Mirrors a UI callback entering a nested main loop while
                    // the outer Engine::pump() is still dispatching events.
                    m_engine->pump();
                }
            }

            FIFE::Engine* m_engine;
            int calls = 0;
    };
} // namespace

TEST_CASE("Engine::pump supports nested pumping from event callbacks", "[engine][nested-pump]")
{
    FIFE::Engine engine;
    engine.getSettings().setRenderBackend("DUMMY_NULL");
    engine.getSettings().setScreenWidth(320);
    engine.getSettings().setScreenHeight(240);
    engine.getSettings().setFullScreen(false);
    engine.init();

    ProbeEvent probe(0);
    engine.getTimeManager()->registerEvent(&probe);

    NestedPumpEvent nested(&engine, 0);
    engine.getTimeManager()->registerEvent(&nested);

    engine.pump();

    CHECK((nested.calls) == (2));
    CHECK((probe.calls) == (2));

    engine.getTimeManager()->unregisterEvent(&nested);
    engine.getTimeManager()->unregisterEvent(&probe);
    engine.destroy();
}
