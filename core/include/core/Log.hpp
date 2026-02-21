#pragma once

#include <cstdint>
#include <format>
#include <string_view>

namespace core
{

enum class LogLevel : uint8_t
{
	Trace,
	Debug,
	Info,
	Warn,
	Error,
	Critical
};

void log_init();

void log_shutdown();

bool log_enabled(LogLevel level);

void log_message(LogLevel level, const char* file, int line,
	const char* func, std::string_view msg);

} // namespace core

// Use "do" for the macros to behave like a single statements.
// Enables unbraced control statements (e.g. single-line if).
// Drop semicolon at the end, user provides it.
// "..." accepts any number of arguments.
// "__VA_ARGS__" expands to whatever was passed.
// OP_LOG_TRACE("x = {}, y = {}", x, y);
// __VA_ARGS__ = "x = {}, y = {}", x, y

#ifdef NDEBUG

// Expand to no-op.

#define OP_LOG_TRACE(...) ((void)0)

#define OP_LOG_DEBUG(...) ((void)0)

#else

#define OP_LOG_TRACE(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Trace)) \
		{ \
			::core::log_message(::core::LogLevel::Trace, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0) 

#define OP_LOG_DEBUG(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Debug)) \
		{ \
			::core::log_message(::core::LogLevel::Debug, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0)

#endif

#define OP_LOG_INFO(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Info)) \
		{ \
			::core::log_message(::core::LogLevel::Info, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0)

#define OP_LOG_WARN(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Warn)) \
		{ \
			::core::log_message(::core::LogLevel::Warn, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0)

#define OP_LOG_ERROR(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Error)) \
		{ \
			::core::log_message(::core::LogLevel::Error, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0)

#define OP_LOG_CRITICAL(...) \
	do \
	{ \
		if (::core::log_enabled(::core::LogLevel::Critical)) \
		{ \
			::core::log_message(::core::LogLevel::Critical, __FILE__, __LINE__, \
				__func__, std::format(__VA_ARGS__)); \
		} \
	} while (0)
