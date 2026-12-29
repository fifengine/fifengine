// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Standard C++ library includes
#include <cstddef>
#include <vector>

// 3rd party library includes
#include <catch2/catch_test_macros.hpp>

// FIFE includes
#include "eventchannel/command/command.h"
#include "eventchannel/command/icommandlistener.h"
#include "eventchannel/eventmanager.h"
#include "eventchannel/key/ikeyfilter.h"
#include "eventchannel/key/ikeylistener.h"
#include "eventchannel/touch/itouchlistener.h"
#include "util/time/timemanager.h"

namespace
{
    class CountingKeyListener : public FIFE::IKeyListener
    {
        public:
            void keyPressed(FIFE::KeyEvent& /*evt*/) override
            {
                ++pressed;
            }

            void keyReleased(FIFE::KeyEvent& /*evt*/) override
            {
                ++released;
            }

            int pressed  = 0;
            int released = 0;
    };

    class CountingCommandListener : public FIFE::ICommandListener
    {
        public:
            void onCommand(FIFE::Command& /*command*/) override
            {
                ++calls;
            }

            int calls = 0;
    };
} // namespace

TEST_CASE("EventManager key listener inventory and clear-all", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingKeyListener first;
    CountingKeyListener second;

    manager.addKeyListener(&first);
    manager.addKeyListener(&second);

    CHECK((manager.getKeyListenerCount()) == (static_cast<std::size_t>(2)));

    std::vector<FIFE::IKeyListener*> listeners = manager.getKeyListeners();
    CHECK((listeners.size()) == (static_cast<std::size_t>(2)));

    manager.removeAllKeyListeners();

    CHECK((manager.getKeyListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getKeyListeners().empty()));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}

TEST_CASE("EventManager command clear-all prevents dispatch", "[eventchannel][eventmanager]")
{
    FIFE::TimeManager timeManager;
    FIFE::EventManager manager;
    CountingCommandListener first;
    CountingCommandListener second;

    manager.addCommandListener(&first);
    manager.addCommandListener(&second);
    CHECK((manager.getCommandListenerCount()) == (static_cast<std::size_t>(2)));

    manager.removeAllCommandListeners();
    CHECK((manager.getCommandListenerCount()) == (static_cast<std::size_t>(0)));

    FIFE::Command cmd;
    manager.dispatchCommand(cmd);

    CHECK((first.calls) == (0));
    CHECK((second.calls) == (0));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}

namespace
{
    class CountingMouseListener : public FIFE::IMouseListener
    {
        public:
            void mouseEntered(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseExited(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mousePressed(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseReleased(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseClicked(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseWheelMovedUp(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseWheelMovedDown(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseWheelMovedRight(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseWheelMovedLeft(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseMoved(FIFE::MouseEvent& /*evt*/) override
            {
            }
            void mouseDragged(FIFE::MouseEvent& /*evt*/) override
            {
            }
    };

    class CountingTextListener : public FIFE::ITextListener
    {
        public:
            void textInput(FIFE::TextEvent& /*evt*/) override
            {
            }
            void textEdit(FIFE::TextEvent& /*evt*/) override
            {
            }
    };

    class CountingSdlListener : public FIFE::ISdlEventListener
    {
        public:
            bool onSdlEvent(SDL_Event& /*evt*/) override
            {
                return false;
            }
    };

    class CountingDropListener : public FIFE::IDropListener
    {
        public:
            void fileDropped(FIFE::DropEvent& /*evt*/) override
            {
            }
    };
} // namespace

TEST_CASE("EventManager mouse listener inventory and clear-all", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingMouseListener first;
    CountingMouseListener second;

    manager.addMouseListener(&first);
    manager.addMouseListener(&second);

    CHECK((manager.getMouseListenerCount()) == (static_cast<std::size_t>(2)));
    std::vector<FIFE::IMouseListener*> listeners = manager.getMouseListeners();
    CHECK((listeners.size()) == (static_cast<std::size_t>(2)));

    manager.removeAllMouseListeners();

    CHECK((manager.getMouseListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getMouseListeners().empty()));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}

TEST_CASE("EventManager text listener inventory and clear-all", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingTextListener first;
    CountingTextListener second;

    manager.addTextListener(&first);
    manager.addTextListenerFront(&second);
    CHECK((manager.getTextListenerCount()) == (static_cast<std::size_t>(2)));

    std::vector<FIFE::ITextListener*> listeners = manager.getTextListeners();
    REQUIRE((listeners.size()) == (static_cast<std::size_t>(2)));
    CHECK((listeners[0]) == (&second));
    CHECK((listeners[1]) == (&first));

    manager.removeAllTextListeners();
    CHECK((manager.getTextListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}

TEST_CASE("EventManager SDL and drop listener inventory and clear-all", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingSdlListener sdlA;
    CountingSdlListener sdlB;
    CountingDropListener dropA;
    CountingDropListener dropB;

    manager.addSdlEventListener(&sdlA);
    manager.addSdlEventListener(&sdlB);
    manager.addDropListener(&dropA);
    manager.addDropListener(&dropB);

    CHECK((manager.getSdlEventListenerCount()) == (static_cast<std::size_t>(2)));
    CHECK((manager.getDropListenerCount()) == (static_cast<std::size_t>(2)));

    manager.removeAllSdlEventListeners();
    manager.removeAllDropListeners();

    CHECK((manager.getSdlEventListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getDropListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getSdlEventListeners().empty()));
    CHECK((manager.getDropListeners().empty()));
    CHECK_FALSE(sdlA.isActive());
    CHECK_FALSE(dropA.isActive());
}

TEST_CASE("EventManager clear-all is idempotent on empty manager", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;

    manager.removeAllKeyListeners();
    manager.removeAllCommandListeners();
    manager.removeAllMouseListeners();
    manager.removeAllTextListeners();
    manager.removeAllTouchListeners();
    manager.removeAllSdlEventListeners();
    manager.removeAllDropListeners();
    manager.removeAllJoystickListeners();

    CHECK((manager.getKeyListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getCommandListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getMouseListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getTextListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getTouchListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getSdlEventListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getDropListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getJoystickListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getJoystickListeners().empty()));
}

TEST_CASE("EventManager getListeners returns a copy", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingKeyListener first;

    manager.addKeyListener(&first);
    std::vector<FIFE::IKeyListener*> copy = manager.getKeyListeners();
    copy.clear();

    CHECK((manager.getKeyListenerCount()) == (static_cast<std::size_t>(1)));
    REQUIRE((manager.getKeyListeners().size()) == (static_cast<std::size_t>(1)));
    CHECK((manager.getKeyListeners()[0]) == (&first));
}

namespace
{
    class CountingTouchListener : public FIFE::ITouchListener
    {
        public:
            void touchDown(FIFE::TouchEvent& /*evt*/) override
            {
            }
    };

    class AcceptAllKeyFilter : public FIFE::IKeyFilter
    {
        public:
            bool isFiltered(FIFE::KeyEvent const & /*event*/) override
            {
                return false;
            }
    };
} // namespace

TEST_CASE("EventManager touch listener inventory and clear-all", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CountingTouchListener first;
    CountingTouchListener second;

    manager.addTouchListener(&first);
    manager.addTouchListener(&second);

    CHECK((manager.getTouchListenerCount()) == (static_cast<std::size_t>(2)));
    std::vector<FIFE::ITouchListener*> listeners = manager.getTouchListeners();
    REQUIRE((listeners.size()) == (static_cast<std::size_t>(2)));

    manager.removeAllTouchListeners();
    CHECK((manager.getTouchListenerCount()) == (static_cast<std::size_t>(0)));
    CHECK((manager.getTouchListeners().empty()));
    CHECK_FALSE(first.isActive());
    CHECK_FALSE(second.isActive());
}

TEST_CASE("EventManager key filter getter reflects installed filter", "[eventchannel][eventmanager]")
{
    FIFE::EventManager manager;
    CHECK((manager.getKeyFilter()) == (static_cast<FIFE::IKeyFilter*>(nullptr)));

    AcceptAllKeyFilter filter;
    manager.setKeyFilter(&filter);
    CHECK((manager.getKeyFilter()) == (&filter));

    manager.setKeyFilter(nullptr);
    CHECK((manager.getKeyFilter()) == (static_cast<FIFE::IKeyFilter*>(nullptr)));
}
