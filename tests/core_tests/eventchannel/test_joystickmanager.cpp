// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <memory>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "eventchannel/joystick/ijoysticklistener.h"
#include "eventchannel/joystick/joystickmanager.h"
#include "util/base/exception.h"

namespace
{
    class DummyJoystickListener : public FIFE::IJoystickListener
    {
        public:
            void axisMotion(FIFE::JoystickEvent& /*evt*/) override
            {
            }
            void hatMotion(FIFE::JoystickEvent& /*evt*/) override
            {
            }
            void buttonPressed(FIFE::JoystickEvent& /*evt*/) override
            {
            }
            void buttonReleased(FIFE::JoystickEvent& /*evt*/) override
            {
            }
            void deviceAdded(FIFE::JoystickEvent& /*evt*/) override
            {
            }
            void deviceRemoved(FIFE::JoystickEvent& /*evt*/) override
            {
            }
    };
} // namespace

TEST_CASE("JoystickManager listener inventory and clear-all", "[eventchannel][joystick]")
{
    std::unique_ptr<FIFE::JoystickManager> manager;
    try {
        manager = std::make_unique<FIFE::JoystickManager>();
    } catch (FIFE::SDLException const & e) {
        SKIP("SDL joystick subsystem unavailable: " << e.what());
    }

    DummyJoystickListener first;
    DummyJoystickListener second;

    manager->addJoystickListener(&first);
    manager->addJoystickListener(&second);
    CHECK((manager->getJoystickListenerCount()) == (static_cast<std::size_t>(2)));

    std::vector<FIFE::IJoystickListener*> listeners = manager->getJoystickListeners();
    REQUIRE((listeners.size()) == (static_cast<std::size_t>(2)));
    CHECK((listeners[0]) == (&first));
    CHECK((listeners[1]) == (&second));

    manager->removeAllJoystickListeners();
    CHECK((manager->getJoystickListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager->getJoystickListeners().empty()));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}
