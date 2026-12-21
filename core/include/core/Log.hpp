#pragma once

#include <cstdint>
#include <format>
#include <string_view>

namespace core
{

enum class LogLevel : std::uint8_t
{
	Trace,
	Debug,
	Info,
	Warn,
	Error,
	Critical,
};

void log_init();

void log_shutdown();

bool log_enabled(LogLevel level);

void log_message(LogLevel level, const char* file, int line, const char* func,
	std::string_view msg);

} // namespace core

// Use "do while" for the macros to behave like a single statements.
// Enables unbraced control statements (e.g. single-line if).
// Drop semicolon at the end, user provides it.
// "..." accepts any number of arguments.
// "__VA_ARGS__" expands to whatever was passed.
// OP_LOG_TRACE("x = {}, y = {}", x, y);
// __VA_ARGS__ = "x = {}, y = {}", x, y

#define OP_LOG(level, ...)                                                     \
	do                                                                         \
	{                                                                          \
		if (::core::log_enabled(level))                                        \
		{                                                                      \
			::core::log_message(level, __FILE__, __LINE__, __func__,           \
				std::format(__VA_ARGS__));                                     \
		}                                                                      \
	} while (0)

#ifdef NDEBUG
// Expand to no-op in release.
#define OP_LOG_TRACE(...) ((void)0)
#define OP_LOG_DEBUG(...) ((void)0)
#else // !NDEBUG
#define OP_LOG_TRACE(...) OP_LOG(::core::LogLevel::Trace, __VA_ARGS__)
#define OP_LOG_DEBUG(...) OP_LOG(::core::LogLevel::Debug, __VA_ARGS__)
#endif // NDEBUG

#define OP_LOG_INFO(...) OP_LOG(::core::LogLevel::Info, __VA_ARGS__)
#define OP_LOG_WARN(...) OP_LOG(::core::LogLevel::Warn, __VA_ARGS__)
#define OP_LOG_ERROR(...) OP_LOG(::core::LogLevel::Error, __VA_ARGS__)
#define OP_LOG_CRITICAL(...) OP_LOG(::core::LogLevel::Critical, __VA_ARGS__)
