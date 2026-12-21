#include "core/Log.hpp"

#include <mutex>

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

namespace core
{

namespace // anonymous
{

// std::once_flag tracks whether something has been performed.
std::once_flag initFlag;
std::shared_ptr<spdlog::logger> logger;

spdlog::level::level_enum to_spdlog(LogLevel level)
{
	switch (level)
	{
		case LogLevel::Trace:
			return spdlog::level::trace;
		case LogLevel::Debug:
			return spdlog::level::debug;
		case LogLevel::Info:
			return spdlog::level::info;
		case LogLevel::Warn:
			return spdlog::level::warn;
		case LogLevel::Error:
			return spdlog::level::err;
		case LogLevel::Critical:
			return spdlog::level::critical;
	}

	return spdlog::level::info;
}

} // anonymous namespace

void log_init()
{
	// std::call_once checks std::once_flag, if unset, it runs the callable,
	// blocks any concurrent callers until it finishes, then marks the flag.
	// All subsequent calls (from any thread) see the flag set and return
	// immediately. Internally uses a mutex (or similiar).
	std::call_once(initFlag,
		[]()
		{
			auto console =
				std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

			console->set_pattern("[%T.%e] [%^%l%$] %v");

			logger = std::make_shared<spdlog::logger>(
				"Outpoint logger", spdlog::sinks_init_list{console});
			spdlog::register_logger(logger);
			spdlog::set_default_logger(logger);
			spdlog::flush_on(spdlog::level::err);

#ifdef NDEBUG
			logger->set_level(spdlog::level::info);
#else  // !NDEBUG
			logger->set_level(spdlog::level::trace);
#endif // NDEBUG
		});
}

void log_shutdown()
{
	logger.reset();
	spdlog::shutdown();
}

bool log_enabled(LogLevel level)
{
	log_init();

	return logger->should_log(to_spdlog(level));
}

void log_message(LogLevel level, const char* file, int line, const char* func,
	std::string_view message)
{
	log_init();
	const spdlog::source_loc sourceLocation{file, line, func};
	logger->log(sourceLocation, to_spdlog(level), message);
}

} // namespace core
