// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_UTIL_LOG_LOGGER_I
#define SWIG_FIFE_UTIL_LOG_LOGGER_I
%module fife
%{
#include "util/log/logger.h"
%}
%include "modules.h"

%template(moduleVector) std::vector<logmodule_t>;

namespace FIFE {


	class LogManager {
	public:
		enum LogLevel {
			LEVEL_DEBUG = 0,
			LEVEL_LOG   = 1,
			LEVEL_WARN  = 2,
   			LEVEL_ERROR = 3
		};
		~LogManager();

		void setLevelFilter(LogLevel level);
		LogLevel getLevelFilter() const;

		void addVisibleModule(logmodule_t module);
		void removeVisibleModule(logmodule_t module);
		void clearVisibleModules();
		bool isVisible(logmodule_t module);

		void setLogToPrompt(bool logtoprompt);
		bool isLogToPrompt();

		void setLogToFile(bool logtofile);
		bool isLogToFile();
		const char* getModuleName(logmodule_t module);

	private:
		LogManager();
	};

	class Logger {
	public:
		Logger(logmodule_t module);
		~Logger();
		void log(LogManager::LogLevel level, const std::string& msg);
	};
}
#endif /* SWIG_FIFE_UTIL_LOG_LOGGER_I */
