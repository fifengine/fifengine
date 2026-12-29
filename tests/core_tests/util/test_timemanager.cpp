// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstdint>
#include <memory>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "util/time/timeevent.h"
#include "util/time/timemanager.h"

namespace
{
    class CountingEvent : public FIFE::TimeEvent
    {
        public:
            explicit CountingEvent(int32_t period = 0) : FIFE::TimeEvent(period)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                ++calls;
            }

            int calls = 0;
    };

    class SelfUnregisterEvent : public FIFE::TimeEvent
    {
        public:
            explicit SelfUnregisterEvent(FIFE::TimeManager* manager) : FIFE::TimeEvent(0), m_manager(manager)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                ++calls;
                if (m_manager != nullptr) {
                    m_manager->unregisterEvent(this);
                    m_manager = nullptr;
                }
            }

            int calls = 0;

        private:
            FIFE::TimeManager* m_manager;
    };

    class RegisterDuringUpdateEvent : public FIFE::TimeEvent
    {
        public:
            RegisterDuringUpdateEvent(FIFE::TimeManager* manager, FIFE::TimeEvent* toRegister) :
                FIFE::TimeEvent(0), m_manager(manager), m_toRegister(toRegister)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                ++calls;
                if ((m_manager != nullptr) && (m_toRegister != nullptr)) {
                    m_manager->registerEvent(m_toRegister);
                    m_toRegister = nullptr;
                }
            }

            int calls = 0;

        private:
            FIFE::TimeManager* m_manager;
            FIFE::TimeEvent* m_toRegister;
    };
} // namespace

TEST_CASE("TimeManager updates registered events", "[time][timemanager]")
{
    FIFE::TimeManager manager;
    CountingEvent event(0);
    manager.registerEvent(&event);

    manager.update();
    manager.update();

    CHECK((event.calls) >= (1));
}

TEST_CASE("TimeEvent destructor unregisters from TimeManager", "[time][timemanager]")
{
    FIFE::TimeManager manager;
    CountingEvent survivor(0);
    manager.registerEvent(&survivor);

    {
        CountingEvent temporary(0);
        manager.registerEvent(&temporary);
        manager.update();
        CHECK((temporary.calls) >= (1));
    }

    // The destroyed temporary must have unregistered itself; updating must not
    // call into a dangling pointer and must still update live events.
    manager.update();
    CHECK((survivor.calls) >= (2));
}

TEST_CASE("TimeManager allows event to unregister itself during update", "[time][timemanager]")
{
    FIFE::TimeManager manager;
    SelfUnregisterEvent self(&manager);
    CountingEvent other(0);

    manager.registerEvent(&self);
    manager.registerEvent(&other);

    manager.update();
    manager.update();

    CHECK((self.calls) == (1));
    CHECK((other.calls) >= (2));
}

TEST_CASE("TimeManager defers events registered during update to next tick", "[time][timemanager]")
{
    FIFE::TimeManager manager;
    CountingEvent late(0);
    RegisterDuringUpdateEvent registrar(&manager, &late);

    manager.registerEvent(&registrar);

    manager.update();
    CHECK((registrar.calls) == (1));
    CHECK((late.calls) == (0));

    manager.update();
    CHECK((late.calls) >= (1));
}

TEST_CASE("TimeManager unregister of unknown event is safe", "[time][timemanager]")
{
    FIFE::TimeManager manager;
    CountingEvent notRegistered(0);

    manager.unregisterEvent(&notRegistered);
    manager.update();

    CHECK((notRegistered.calls) == (0));
}
