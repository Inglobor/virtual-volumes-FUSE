#include "Logging.h"

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

#include <iostream>
#include <string>
#include <cstdarg>

#include <stdio.h>
#include <string.h>

T_ModuleApi_LoggerCallback g_GlobalLoggerCallback = nullptr;
LogLevel g_GlobalMinimumLogLevel = LogLevel::Info;

void SetGlobalLoggerCallback(T_ModuleApi_LoggerCallback globalLoggerCallback)
{
	if (globalLoggerCallback == nullptr)
	{
		g_GlobalLoggerCallback = nullptr;
		fuse_set_log_func(nullptr);
	}
	else
	{
		g_GlobalLoggerCallback = *globalLoggerCallback;
		fuse_set_log_func(Fuse_LogCallback);
	}
}

void SetGlobalMinimumLogLevel(LogLevel level)
{
	g_GlobalMinimumLogLevel = level;
}

void LogImpl(T_ModuleApi_LoggerCallback& logger, LogLevel minLevel, LogLevel level, const char * format, va_list args)
{
	if (level < minLevel)
	{
		return;
	}

	char buffer[1024];

	vsnprintf(buffer, 1024, format, args);
	logger(level, buffer);
}

void LogV(LogLevel level, const char * format, va_list args)
{
	if (g_GlobalLoggerCallback == nullptr)
	{
		return;
	}

	LogImpl(g_GlobalLoggerCallback, g_GlobalMinimumLogLevel, level, format, args);
}

void Log(LogLevel level, const char * format, ...)
{
	if (g_GlobalLoggerCallback == nullptr)
	{
		return;
	}

	va_list args;

	va_start(args, format);
	LogImpl(g_GlobalLoggerCallback, g_GlobalMinimumLogLevel, level, format, args);
	va_end(args);
}

void LogInformation(const char * format, ...) 
{
	va_list args;

	va_start(args, format);
	LogV(LogLevel::Info, format, args);
	va_end(args);
}

void LogError(const char * format, ...) 
{
	va_list args;

	va_start(args, format);
	LogV(LogLevel::Error, format, args);
	va_end(args);
}

void Fuse_LogCallback(enum fuse_log_level level, const char *fmt, va_list ap)
{
	switch (level)
	{
		case FUSE_LOG_EMERG:
        case FUSE_LOG_CRIT:
			LogV(LogLevel::Fatal, fmt, ap);
			
			return;

        case FUSE_LOG_WARNING:
			LogV(LogLevel::Warning, fmt, ap);

			return;

        case FUSE_LOG_NOTICE:
        case FUSE_LOG_INFO:
			LogV(LogLevel::Info, fmt, ap);

			return;
			
        case FUSE_LOG_DEBUG:
			LogV(LogLevel::Debug, fmt, ap);

			return;

        case FUSE_LOG_ALERT:
        case FUSE_LOG_ERR:
		default:
			LogV(LogLevel::Error, fmt, ap);

			return;
	}
}
