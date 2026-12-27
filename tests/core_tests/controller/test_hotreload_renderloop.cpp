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
#include "eventchannel/eventmanager.h"
#include "gui/fifechan/console/console.h"
#include "gui/fifechan/fifechanmanager.h"
#include "model/metamodel/modelcoords.h"
#include "model/model.h"
#include "model/structures/instance.h"
#include "model/structures/layer.h"
#include "model/structures/map.h"
#include "util/time/timeevent.h"
#include "util/time/timemanager.h"

namespace
{
    class CountingReloadEvent : public FIFE::TimeEvent
    {
        public:
            explicit CountingReloadEvent(int32_t period = 0) : FIFE::TimeEvent(period)
            {
            }

            void updateEvent(uint32_t /*time*/) override
            {
                ++calls;
            }

            int calls = 0;
    };

    class ThrowingConsoleExecuter : public FIFE::ConsoleExecuter
    {
        public:
            void onToolsClick() override
            {
            }

            std::string onConsoleCommand(std::string const & /*command*/) override
            {
                throw std::runtime_error("reload failure");
            }
    };

    class EchoConsoleExecuter : public FIFE::ConsoleExecuter
    {
        public:
            void onToolsClick() override
            {
            }

            std::string onConsoleCommand(std::string const & command) override
            {
                last = command;
                return "ok";
            }

            std::string last;
    };

    struct RealBackendFixture
    {
            FIFE::Engine engine;
            bool ready = false;

            explicit RealBackendFixture(std::string const & backend)
            {
                engine.getSettings().setRenderBackend(backend);
                engine.getSettings().setScreenWidth(320);
                engine.getSettings().setScreenHeight(240);
                engine.getSettings().setFullScreen(false);
                engine.getSettings().setVSync(false);

                try {
                    engine.init();
                } catch (std::exception const & e) {
                    SKIP("Real render backend not available (" << backend << "): " << e.what());
                }

                auto manager = std::make_unique<FIFE::FifechanManager>();
                manager->setConsoleEnabled(false);
                manager->init(backend, 320, 240);
                engine.setGuiManager(std::move(manager));
                ready = true;
            }

            ~RealBackendFixture()
            {
                if (ready) {
                    engine.destroy();
                    // Engine::destroy() calls TTF_Quit(); restore global TTF state.
                    TTF_Init();
                }
            }

            RealBackendFixture(RealBackendFixture const &)            = delete;
            RealBackendFixture& operator=(RealBackendFixture const &) = delete;
            RealBackendFixture(RealBackendFixture&&)                  = delete;
            RealBackendFixture& operator=(RealBackendFixture&&)       = delete;
    };

    void run_live_reload_render_loop(std::string const & backend)
    {
        RealBackendFixture f(backend);

        // Real map/layer content gives the renderer a live world during the loop.
        FIFE::Map* map = f.engine.getModel()->createMap("hotreload_map");
        REQUIRE((map) != (nullptr));
        FIFE::Layer* layer = map->createLayer("ground", f.engine.getModel()->getCellGrid("square"));
        REQUIRE((layer) != (nullptr));
        FIFE::Object* object = f.engine.getModel()->createObject("obj", "ns");
        REQUIRE((object) != (nullptr));
        FIFE::Instance* instance = layer->createInstance(object, FIFE::ModelCoordinate(0, 0, 0), "inst");
        REQUIRE((instance) != (nullptr));

        CountingReloadEvent periodic(0);
        f.engine.getTimeManager()->registerEvent(&periodic);

        FIFE::Console console;
        ThrowingConsoleExecuter throwing;
        console.setConsoleExecuter(&throwing);

        // Simulate a live reload/render loop: pump frames while mutating
        // listeners, console executer, GUI manager, and time events.
        for (int i = 0; i < 20; ++i) {
            if (i == 5) {
                // Failed reload/command must not break the running loop.
                CHECK_NOTHROW(console.execute("reload broken.module"));
            }

            if (i == 8) {
                // Replace GUI manager mid-loop (hot-reload detach path).
                f.engine.setGuiManager(nullptr);
                auto replacement = std::make_unique<FIFE::FifechanManager>();
                replacement->setConsoleEnabled(false);
                replacement->init(backend, 320, 240);
                f.engine.setGuiManager(std::move(replacement));
            }

            if (i == 10) {
                // Successful command after failure/replacement.
                EchoConsoleExecuter echo;
                console.setConsoleExecuter(&echo);
                CHECK_NOTHROW(console.execute("reload ok.module"));
                CHECK((echo.last) == ("reload ok.module"));
                console.setConsoleExecuter(&throwing);
            }

            if (i == 12) {
                // Event/listener churn during an active render loop.
                f.engine.getEventManager()->removeAllCommandListeners();
                f.engine.getEventManager()->removeAllKeyListeners();
                f.engine.getEventManager()->removeAllMouseListeners();
            }

            if (i == 15) {
                // Destroy a time event while manager is active (destructor unregisters).
                auto transient = std::make_unique<CountingReloadEvent>(0);
                f.engine.getTimeManager()->registerEvent(transient.get());
                f.engine.pump();
                transient.reset();
            }

            CHECK_NOTHROW(f.engine.pump());
        }

        CHECK((periodic.calls) >= (1));

        // Engine still alive and responsive after the reload/render loop.
        EchoConsoleExecuter finalExec;
        console.setConsoleExecuter(&finalExec);
        CHECK_NOTHROW(console.execute("status"));
        CHECK((finalExec.last) == ("status"));

        f.engine.getTimeManager()->unregisterEvent(&periodic);
        CHECK((instance->getLocationRef().getLayer()) == (layer));
    }
} // namespace

TEST_CASE("Live in-process reload/render loop survives on real SDL backend", "[hotreload][renderloop][sdl]")
{
    run_live_reload_render_loop("SDL");
}

TEST_CASE("Live in-process reload/render loop survives on real OpenGL backend", "[hotreload][renderloop][opengl]")
{
    run_live_reload_render_loop("OpenGL");
}
