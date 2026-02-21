#include "core/Assert.hpp"

#include <cstdio>
#include <cstdlib>

namespace core
{

void assert_fail(const char* expr, const char* file,
	int line, const char* func)
{
	std::fprintf(stderr,
		"Assertion failed: %s\n  File: %s\n  Line: %d\n  Function: %s\n",
		expr, file, line, func);

#if defined(_MSC_VER)
	__debugbreak();
#else
	std::abort();
#endif
}

} // namespace core
