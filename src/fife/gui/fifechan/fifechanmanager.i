// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_GUI_FIFECHAN_FIFECHANMANAGER_I
#define SWIG_FIFE_GUI_FIFECHAN_FIFECHANMANAGER_I
%{
#include <fifechan.hpp>
#include "gui/fifechan/fifechanmanager.h"
#include "gui/guimanager.h"
%}

%include "gui/guimanager.i"

namespace fcn {
	class Widget;
	class Font {
	public:
		virtual ~Font();
		virtual int getWidth(std::string_view text) const = 0;
		virtual int getHeight() const = 0;
	};
}
namespace FIFE {
	class Console;
	class Cursor;
	
	class FifechanManager : public IGUIManager {
	public:
		FifechanManager();
		virtual ~FifechanManager();
		
		void init(const std::string& backend, int32_t screenWidth, int32_t	screenHeight);

		%feature("docstring") setDPIScale "Apply the extra GUI scale for the display content scale. TrueType fonts are re-rasterized; bitmap fonts keep their native size. Use EngineSettings.setGUIScalingEnabled(False) to disable automatic scaling.";
		void setDPIScale(float scale);
		float getDPIScale() const;

		Console* getConsole() const;
		void setConsoleEnabled(bool console);
		bool isConsoleEnabled() const;

		void setCursor(Cursor* cursor);
		Cursor* getCursor() const;

		void add(fcn::Widget* widget);
		void remove(fcn::Widget* widget);
		
		fcn::Font* createFont(const std::string& path, uint32_t size);
		void releaseFont(fcn::Font* font);
		void invalidateFonts();
		fcn::Font* setDefaultFont(const std::string& path, uint32_t size);
		fcn::Font* getDefaultFont();
		
		KeyEvent translateKeyEvent(const fcn::KeyEvent& evt);
		MouseEvent translateMouseEvent(const fcn::MouseEvent& evt);

		void setTabbingEnabled(bool tabbing);
		bool isTabbingEnabled() const;
	private:
		virtual void turn();
		virtual void resizeTopContainer(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
		virtual bool onSdlEvent(SDL_Event& evt);
	};
}
#endif /* SWIG_FIFE_GUI_FIFECHAN_FIFECHANMANAGER_I */
