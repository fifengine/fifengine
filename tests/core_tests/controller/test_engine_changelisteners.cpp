// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "controller/engine.h"

namespace
{
    class ProbeListener : public FIFE::IEngineChangeListener
    {
        public:
            void onWindowModeChanged(FIFE::WindowSettings const & /*newmode*/) override
            {
                ++modeChanges;
            }

            int modeChanges = 0;
    };
} // namespace

TEST_CASE("Engine change listener inventory can be cleared", "[engine]")
{
    FIFE::Engine engine;
    ProbeListener first;
    ProbeListener second;

    engine.addChangeListener(&first);
    engine.addChangeListener(&second);

    std::vector<FIFE::IEngineChangeListener*> const & listeners = engine.getChangeListeners();
    REQUIRE((listeners.size()) == (static_cast<size_t>(2)));
    CHECK((listeners[0]) == (&first));
    CHECK((listeners[1]) == (&second));

    engine.removeAllChangeListeners();

    CHECK((engine.getChangeListeners().empty()));

    // Removing after clear is a no-op.
    engine.removeChangeListener(&first);
    CHECK((engine.getChangeListeners().empty()));
}
