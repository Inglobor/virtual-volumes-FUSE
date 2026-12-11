#pragma once

#include "Platform.h"

#include <fuse3/fuse_log.h>

#include <cstdarg>

extern "C"
{
	enum class LogLevel: unsigned int
	{
		Verbose = 0,
		Trace = 0,
		Debug = 1,
		Info = 2,
		Warning = 3,
		Error = 4,
		Fatal = 5,
	};

	typedef void(*T_ModuleApi_LoggerCallback)(LogLevel level, TRAW_STRING_PTR message);
}

void SetGlobalLoggerCallback(T_ModuleApi_LoggerCallback globalLoggerCallback);
void SetGlobalMinimumLogLevel(LogLevel level);

void Log(LogLevel level, const char * format, ...);
void LogV(LogLevel level, const char * format, va_list args);

void LogInformation(const char * format, ...);
void LogError(const char * format, ...);

void LogImpl(T_ModuleApi_LoggerCallback& logger, LogLevel minLevel, LogLevel level, const char * format, va_list args);
void Fuse_LogCallback(enum fuse_log_level level, const char *fmt, va_list ap);
