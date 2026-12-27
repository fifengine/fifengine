// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_EVENTCHANNEL_EVENTCHANNEL_I
#define SWIG_FIFE_EVENTCHANNEL_EVENTCHANNEL_I
%module fife
%{
#include "eventchannel/base/event.h"
#include "eventchannel/base/inputevent.h"
#include "eventchannel/command/command.h"
#include "eventchannel/command/commandids.h"
#include "eventchannel/command/icommandlistener.h"
#include "eventchannel/drop/dropevent.h"
#include "eventchannel/drop/idroplistener.h"
#include "eventchannel/joystick/joystick.h"
#include "eventchannel/joystick/joystickevent.h"
#include "eventchannel/joystick/ijoysticklistener.h"
#include "eventchannel/key/key.h"
#include "eventchannel/key/keyevent.h"
#include "eventchannel/key/ikeylistener.h"
#include "eventchannel/key/ikeyfilter.h"
#include "eventchannel/text/text.h"
#include "eventchannel/text/textevent.h"
#include "eventchannel/text/itextlistener.h"
#include "eventchannel/source/eventsourcetypes.h"
#include "eventchannel/source/ieventsource.h"
#include "eventchannel/mouse/mouseevent.h"
#include "eventchannel/mouse/imouselistener.h"
#include "eventchannel/touch/touchevent.h"
#include "eventchannel/touch/itouchlistener.h"
#include "eventchannel/sdl/isdleventlistener.h"
#include "eventchannel/eventmanager.h"
%}

// ignore overload operator
%ignore FIFE::Key::operator=;
%include "eventchannel/key/key.h"
// The generated enum has DELETE (SDLK_DELETE), which clashes with C++ delete.
%rename(DELETE) FIFE::Keys::KEY_DELETE;
%include "eventchannel/key/key_gen.h"
// ignore overload operator
%ignore FIFE::Text::operator=;
%include "eventchannel/text/text.h"
%include "eventchannel/source/eventsourcetypes.h"
%include "eventchannel/command/commandids.h"

namespace FIFE {
	%feature("director") IEventSource;
	class IEventSource {
	public:
		virtual EventSourceType getEventSourceType() = 0;
		virtual ~IEventSource();
	};

	class Event {
	public:
		virtual void consume();
		virtual bool isConsumed() const;
		virtual IEventSource* getSource();
		virtual uint64_t getTimeStamp64() const;
		virtual void setTimeStamp64(uint64_t timestamp);
		virtual std::string getDebugString() const;
		virtual const std::string& getName() const;
		virtual ~Event() {}
	private:
		Event();
	};

	class InputEvent: public Event {
	public:
		virtual bool isConsumedByWidgets() const;
		virtual bool isAltPressed() const;
		virtual bool isControlPressed() const;
		virtual bool isMetaPressed() const;
		virtual bool isShiftPressed() const;
		virtual ~InputEvent() {}
	private:
		InputEvent();
	};

	class Command: public Event {
	public:
		Command();
		virtual ~Command();

		CommandType getCommandType();
		void setCommandType(CommandType type);

		int32_t getCode() const;
		void setCode(int32_t code);

		virtual void setSource(IEventSource* source);
		virtual void setTimeStamp64(uint64_t timestamp);
	};

	%feature("director") ICommandListener;
	class ICommandListener {
	public:
		virtual void onCommand(Command& command) = 0;
		virtual ~ICommandListener() {}
	};

%feature("docstring") FIFE::KeyEvent "Represents a keyboard key press or release event.

Carries a semantic :class:`fife.Key` (layout-independent SDL3 keycode)
and modifier state.

Example::

    def keyPressed(self, evt):
        if evt.getKey().getValue() == fife.RETURN:
            print(\"Enter pressed\")
        if evt.isShiftPressed():
            print(\"with Shift\")
"

	class KeyEvent: public InputEvent  {
	public:
		enum KeyEventType {
			UNKNOWN = -1,
			PRESSED = 0,
			RELEASED
		};
		virtual KeyEventType getType() const;
		virtual bool isNumericPad() const;
		virtual const Key& getKey() const;
		virtual ~KeyEvent();
	private:
		KeyEvent();
	};

	%feature("director") IKeyListener;
	class IKeyListener {
	public:
		virtual void keyPressed(KeyEvent& evt) = 0;
		virtual void keyReleased(KeyEvent& evt) = 0;
		virtual bool isGlobalListener() const;
		virtual void setGlobalListener(bool global);
		virtual ~IKeyListener();
	};

	class TextEvent: public InputEvent  {
	public:
		enum TextEventType {
			UNKNOWN = 0,
			INPUT = 1,
			EDIT = 2
		};
		virtual TextEventType getType() const;
		virtual const Text& getText() const;
		virtual ~TextEvent();
	private:
		TextEvent();
	};

	%feature("director") ITextListener;
	class ITextListener {
	public:
		virtual void textInput(TextEvent& evt) = 0;
		virtual void textEdit(TextEvent& evt) = 0;
		virtual ~ITextListener();
	};

	%feature("director") ISdlEventListener;
	class ISdlEventListener {
	public:
		virtual bool onSdlEvent(SDL_Event& evt) = 0;
		virtual ~ISdlEventListener();
	};

	class MouseEvent: public InputEvent {
	public:
		enum MouseEventType {
			UNKNOWN_EVENT = -1,
			MOVED = 0,
			PRESSED,
			RELEASED,
			WHEEL_MOVED_DOWN,
			WHEEL_MOVED_UP,
			WHEEL_MOVED_RIGHT,
			WHEEL_MOVED_LEFT,
			CLICKED,
			ENTERED,
			EXITED,
			DRAGGED
		};

		enum MouseButtonType {
			EMPTY = 0,
			LEFT = 1,
			RIGHT = 2,
			MIDDLE = 4,
			X1 = 8,
			X2 = 16,
			UNKNOWN_BUTTON = 32
		};
        virtual int32_t getX() const;
        virtual int32_t getY() const;
        %feature("docstring") getXInPoints "Logical (point) x coordinate, unaffected by DPI scale.";
        int32_t getXInPoints() const;
        %feature("docstring") getYInPoints "Logical (point) y coordinate, unaffected by DPI scale.";
        int32_t getYInPoints() const;
        %feature("docstring") getXInPixels "Pixel x coordinate, scaled by the given DPI factor.";
        int32_t getXInPixels(float dpiScale) const;
        %feature("docstring") getYInPixels "Pixel y coordinate, scaled by the given DPI factor.";
        int32_t getYInPixels(float dpiScale) const;
        %feature("docstring") getWheelDeltaX "Signed smooth-scroll amount on the horizontal axis.\n\nFor real wheel events this mirrors SDL's wheel.x; positive is right. For touch gestures it carries the normalized pan delta.";
        float getWheelDeltaX() const;
        %feature("docstring") getWheelDeltaY "Signed smooth-scroll amount on the vertical axis.\n\nPositive is up (away from the user), matching SDL's wheel convention.";
        float getWheelDeltaY() const;
        virtual MouseEventType getType() const;
		virtual MouseButtonType getButton() const;
		virtual ~MouseEvent();
	private:
		MouseEvent();
	};

	%feature("director") IMouseListener;
	%feature("docstring") IMouseListener "Mouse event listener.\n\nAll callbacks have default no-op implementations, so a subclass only\nneeds to override the events it cares about. This keeps a Python\nlistener that omits e.g. mouseWheelMovedLeft from aborting the process\nwhen a horizontal wheel event arrives.";
	class IMouseListener {
	public:
		// Keep these non-pure, matching imouselistener.h. If they are declared
		// pure here, SWIG's director upcall raises DirectorPureVirtualException
		// when a Python subclass inherits the unimplemented wrapper.
		virtual void mouseEntered(MouseEvent& evt);
		virtual void mouseExited(MouseEvent& evt);
		virtual void mousePressed(MouseEvent& evt);
		virtual void mouseReleased(MouseEvent& evt);
		virtual void mouseClicked(MouseEvent& evt);
		virtual void mouseWheelMovedUp(MouseEvent& evt);
		virtual void mouseWheelMovedDown(MouseEvent& evt);
		virtual void mouseWheelMovedRight(MouseEvent& evt);
		virtual void mouseWheelMovedLeft(MouseEvent& evt);
		virtual void mouseMoved(MouseEvent& evt);
		virtual void mouseDragged(MouseEvent& evt);
		virtual bool isGlobalListener() const;
		virtual void setGlobalListener(bool global);
		virtual ~IMouseListener();
	};

	class TouchEvent: public InputEvent {
	public:
		enum TouchEventType {
			UNKNOWN = -1,
			DOWN = 0,
			UP,
			MOTION,
			CANCELED,
			PINCH_BEGIN,
			PINCH_UPDATE,
			PINCH_END
		};

		virtual TouchEventType getType() const;
		virtual uint64_t getTouchId() const;
		virtual uint64_t getFingerId() const;
		virtual int32_t getX() const;
		virtual int32_t getY() const;
		virtual float getNormalizedX() const;
		virtual float getNormalizedY() const;
		virtual float getDeltaX() const;
		virtual float getDeltaY() const;
		virtual float getPressure() const;
		virtual float getScale() const;
		virtual int32_t getFingerCount() const;
		virtual bool isTrackpad() const;
		virtual bool isPinch() const;
		virtual ~TouchEvent();
	private:
		TouchEvent();
	};

	%feature("director") ITouchListener;
	%feature("docstring") ITouchListener "Raw touch and pinch event listener.\n\nAll callbacks have default no-op implementations, so a subclass only\nneeds to override the gestures it cares about. Mouse listeners still\nreceive synthesized mouse events for compatibility.";
	class ITouchListener {
	public:
		virtual void touchDown(TouchEvent& evt);
		virtual void touchUp(TouchEvent& evt);
		virtual void touchMotion(TouchEvent& evt);
		virtual void touchCanceled(TouchEvent& evt);
		virtual void pinchBegin(TouchEvent& evt);
		virtual void pinchUpdate(TouchEvent& evt);
		virtual void pinchEnd(TouchEvent& evt);
		virtual bool isGlobalListener() const;
		virtual void setGlobalListener(bool global);
		virtual ~ITouchListener();
	};

	%feature("director") IKeyFilter;
	class IKeyFilter {
	public:
		virtual bool isFiltered(const KeyEvent& evt) = 0;
		virtual ~IKeyFilter();
	};

	class DropEvent: public InputEvent  {
	public:
		virtual const std::string& getPath() const;
		virtual ~DropEvent();
	private:
		DropEvent();
	};

	%feature("director") IDropListener;
	class IDropListener {
	public:
		virtual void fileDropped(DropEvent& evt) = 0;
		virtual ~IDropListener();
	};

	class Joystick {
	public:
		enum Hat {
			HAT_INVALID = -1,
			HAT_CENTERED = 0,
			HAT_UP = 1,
			HAT_RIGHT = 2,
			HAT_DOWN = 4,
			HAT_LEFT = 8,
			HAT_RIGHTUP = 3,
			HAT_RIGHTDOWN = 6,
			HAT_LEFTUP = 9,
			HAT_LEFTDOWN = 12
		};

		enum ContollerAxis {
			CONTOLLER_AXIS_INVALID = -1,
			CONTOLLER_AXIS_LEFTX,
			CONTOLLER_AXIS_LEFTY,
			CONTOLLER_AXIS_RIGHTX,
			CONTOLLER_AXIS_RIGHTY,
			CONTOLLER_AXIS_TRIGGERLEFT,
			CONTOLLER_AXIS_TRIGGERRIGHT,
			CONTOLLER_AXIS_MAX
		};

		enum ControllerButton {
			CONTOLLER_BUTTON_INVALID = -1,
			CONTOLLER_BUTTON_A,
			CONTOLLER_BUTTON_B,
			CONTOLLER_BUTTON_X,
			CONTOLLER_BUTTON_Y,
			CONTOLLER_BUTTON_BACK,
			CONTOLLER_BUTTON_GUIDE,
			CONTOLLER_BUTTON_START,
			CONTOLLER_BUTTON_LEFTSTICK,
			CONTOLLER_BUTTON_RIGHTSTICK,
			CONTOLLER_BUTTON_LEFTSHOULDER,
			CONTOLLER_BUTTON_RIGHTSHOULDER,
			CONTOLLER_BUTTON_DPAD_UP,
			CONTOLLER_BUTTON_DPAD_DOWN,
			CONTOLLER_BUTTON_DPAD_LEFT,
			CONTOLLER_BUTTON_DPAD_RIGHT,
			CONTOLLER_BUTTON_MAX
		};

		~Joystick();

		int32_t getDeviceIndex() const;
		int32_t getInstanceId() const;
		std::string getGuid();
		std::string getName();

		bool isConnected() const;
		bool isController() const;

		uint8_t getNumberOfAxes() const;
		uint8_t getNumberOfButtons() const;
		uint8_t getNumberOfHats() const;
		float getAxisValue(int8_t axis) const;
		int8_t getHatValue(int8_t hat) const;
		bool isButtonPressed(int8_t button) const;

	private:
		Joystick(int32_t joystickId, int32_t deviceIndex);
	};

	class JoystickEvent: public InputEvent  {
	public:
		enum JoystickEventType {
			UNKNOWN_EVENT = 0,
			AXIS_MOTION,
			HAT_MOTION,
			BUTTON_PRESSED,
			BUTTON_RELEASED,
			DEVICE_ADDED,
			DEVICE_REMOVED
		};
		JoystickEventType getType() const;
		int32_t getInstanceId() const;
		int16_t getAxis() const;
		float getAxisValue() const;
		int16_t getHat() const;
		int16_t getHatValue() const;
		int16_t getButton() const;
		bool isController() const;
		virtual ~JoystickEvent();
	private:
		JoystickEvent();
	};

	%feature("director") IJoystickListener;
	class IJoystickListener {
	public:
		virtual void axisMotion(JoystickEvent& evt) = 0;
		virtual void hatMotion(JoystickEvent& evt) = 0;
		virtual void buttonPressed(JoystickEvent& evt) = 0;
		virtual void buttonReleased(JoystickEvent& evt) = 0;
		virtual void deviceAdded(JoystickEvent& evt) = 0;
		virtual void deviceRemoved(JoystickEvent& evt) = 0;
		virtual ~IJoystickListener();
	};

	class EventManager {
	public:
		EventManager();
		virtual ~EventManager();
		void addCommandListener(ICommandListener* listener);
		void addCommandListenerFront(ICommandListener* listener);
		void removeCommandListener(ICommandListener* listener);
		size_t getCommandListenerCount() const;
		void removeAllCommandListeners();
		void addKeyListener(IKeyListener* listener);
		void addKeyListenerFront(IKeyListener* listener);
		void removeKeyListener(IKeyListener* listener);
		size_t getKeyListenerCount() const;
		void removeAllKeyListeners();
		void addTextListener(ITextListener* listener);
		void addTextListenerFront(ITextListener* listener);
		void removeTextListener(ITextListener* listener);
		size_t getTextListenerCount() const;
		void removeAllTextListeners();
		void addMouseListener(IMouseListener* listener);
		void addMouseListenerFront(IMouseListener* listener);
		void removeMouseListener(IMouseListener* listener);
		size_t getMouseListenerCount() const;
		void removeAllMouseListeners();
		void addTouchListener(ITouchListener* listener);
		void addTouchListenerFront(ITouchListener* listener);
		void removeTouchListener(ITouchListener* listener);
		size_t getTouchListenerCount() const;
		void removeAllTouchListeners();
		void addDropListener(IDropListener* listener);
		void addDropListenerFront(IDropListener* listener);
		void removeDropListener(IDropListener* listener);
		size_t getDropListenerCount() const;
		void removeAllDropListeners();
		void addJoystickListener(IJoystickListener* listener);
		void addJoystickListenerFront(IJoystickListener* listener);
		void removeJoystickListener(IJoystickListener* listener);
		size_t getJoystickListenerCount() const;
		void removeAllJoystickListeners();

		void addSdlEventListener(ISdlEventListener* listener);
		void addSdlEventListenerFront(ISdlEventListener* listener);
		void removeSdlEventListener(ISdlEventListener* listener);
		size_t getSdlEventListenerCount() const;
		void removeAllSdlEventListeners();

		EventSourceType getEventSourceType();
		void dispatchCommand(Command& command);
		void setKeyFilter(IKeyFilter* keyFilter);
		IKeyFilter* getKeyFilter() const;

		void setMouseSensitivity(float sensitivity);
		float getMouseSensitivity() const;
		void setMouseAccelerationEnabled(bool acceleration);
		bool isMouseAccelerationEnabled() const;

		bool isClipboardText() const;
		std::string getClipboardText() const;
		void setClipboardText(const std::string& text);

		Joystick* getJoystick(int32_t instanceId);
		uint8_t getJoystickCount() const;
		void loadGamepadMapping(const std::string& file);
		void saveGamepadMapping(const std::string guid, const std::string& file);
		void saveGamepadMappings(const std::string& file);
		std::string getGamepadStringMapping(const std::string& guid);
		void setGamepadStringMapping(const std::string& mapping);
	};
};

%pythoncode %{
# Backward compatibility: expose module-level key constants on Key class
import sys as _sys
_mod = _sys.modules[__name__]
for _name in dir(_mod):
    _val = getattr(_mod, _name, None)
    if not isinstance(_val, int):
        continue
    if _name.startswith('__') or _name == 'FIFE_SDL_KEYMAP_VERSION':
        continue
    if _name[0].isalpha() and _name[0].islower():
        continue
    setattr(Key, _name, _val)
%}
#endif /* SWIG_FIFE_EVENTCHANNEL_EVENTCHANNEL_I */
