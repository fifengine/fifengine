// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

// 3rd party library includes
#include <SDL3_ttf/SDL_ttf.h>

#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "controller/engine.h"
#include "gui/fifechan/console/console.h"
#include "gui/fifechan/fifechanmanager.h"

namespace
{
    class ThrowingConsoleExecuter : public FIFE::ConsoleExecuter
    {
        public:
            void onToolsClick() override
            {
            }

            std::string onConsoleCommand(std::string const & /*command*/) override
            {
                throw std::runtime_error("boom");
            }
    };

    class UnknownThrowingConsoleExecuter : public FIFE::ConsoleExecuter
    {
        public:
            void onToolsClick() override
            {
            }

            std::string onConsoleCommand(std::string const & /*command*/) override
            {
                throw 7; // NOLINT(hicpp-exception-baseclass)
            }
    };

    struct GuiFixture
    {
            FIFE::Engine engine;

            GuiFixture()
            {
                engine.getSettings().setRenderBackend("DUMMY_NULL");
                engine.getSettings().setScreenWidth(640);
                engine.getSettings().setScreenHeight(480);
                engine.init();

                auto manager = std::make_unique<FIFE::FifechanManager>();
                // Console is not created during init; we construct Console
                // explicitly in tests after fonts/gui are ready.
                manager->setConsoleEnabled(false);
                manager->init("DUMMY_NULL", 640, 480);
                engine.setGuiManager(std::move(manager));
            }

            ~GuiFixture()
            {
                engine.destroy();
                // Engine::destroy() calls TTF_Quit(); restore global TTF state so
                // subsequent tests in the same binary can still load fonts.
                TTF_Init();
            }

            GuiFixture(GuiFixture const &)            = delete;
            GuiFixture& operator=(GuiFixture const &) = delete;
            GuiFixture(GuiFixture&&)                  = delete;
            GuiFixture& operator=(GuiFixture&&)       = delete;
    };
} // namespace

TEST_CASE("Console execute contains executer exceptions and keeps executer attached", "[gui][console]")
{
    GuiFixture f;
    FIFE::Console console;
    REQUIRE((console.getConsoleExecuter()) == (static_cast<FIFE::ConsoleExecuter*>(nullptr)));

    ThrowingConsoleExecuter throwing;
    console.setConsoleExecuter(&throwing);
    CHECK((console.getConsoleExecuter()) == (&throwing));
    CHECK_NOTHROW(console.execute("explode"));
    CHECK((console.getConsoleExecuter()) == (&throwing));

    UnknownThrowingConsoleExecuter unknown;
    console.setConsoleExecuter(&unknown);
    CHECK_NOTHROW(console.execute("explode-unknown"));
    CHECK((console.getConsoleExecuter()) == (&unknown));

    console.removeConsoleExecuter();
    CHECK((console.getConsoleExecuter()) == (static_cast<FIFE::ConsoleExecuter*>(nullptr)));
}

TEST_CASE("Engine detaches old GUI manager when replaced", "[engine][gui]")
{
    GuiFixture f;
    REQUIRE((f.engine.getGuiManager()) != (nullptr));

    // Replacing with nullptr must detach and destroy the old GUI manager.
    CHECK_NOTHROW(f.engine.setGuiManager(nullptr));
    CHECK((f.engine.getGuiManager()) == (static_cast<FIFE::IGUIManager*>(nullptr)));
}
