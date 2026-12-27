// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_GUI_FIFECHAN_CONSOLE_CONSOLE_I
#define SWIG_FIFE_GUI_FIFECHAN_CONSOLE_CONSOLE_I
%{
#include "gui/fifechan/console/console.h"
%}

%exception FIFE::Console::execute %{
	try {
		$action
	} catch (std::exception const& e) {
		if (PyErr_Occurred()) {
			// Director left Python error indicator set before throwing.
			PyErr_Clear();
		}
		SWIG_exception(SWIG_RuntimeError, e.what());
	} catch (...) {
		if (PyErr_Occurred()) {
			PyErr_Clear();
		}
		SWIG_exception(SWIG_UnknownError, "unknown exception");
	}
	if (PyErr_Occurred()) {
		// C++ contained the director fault, but the director left Python's
		// error indicator set before throwing. Clear it so the call returns
		// normally to Python instead of surfacing a SystemError.
		PyErr_Clear();
	}
%}

namespace FIFE {
	%feature("director") ConsoleExecuter;
	class ConsoleExecuter {
	public:
		virtual ~ConsoleExecuter() {}
		virtual void onToolsClick() = 0;
		virtual std::string onConsoleCommand(const std::string& command) = 0;
	};

	class Console {
	public:
		void show();
		void hide();
		void clear();
		void toggleShowHide();
		void execute(std::string const & cmd);
		void println( const std::string & s );
		void setConsoleExecuter(ConsoleExecuter* consoleexec);
		void removeConsoleExecuter();
		ConsoleExecuter* getConsoleExecuter() const;
	};
}
#endif /* SWIG_FIFE_GUI_FIFECHAN_CONSOLE_CONSOLE_I */
