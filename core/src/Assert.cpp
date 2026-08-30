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

	// Below are so called compiler intrinsics.
	// They are special identifiers the compiler emits machine code for.
	// Similiar to macros, but while macros get expanded in the preprocessor,
	// intrinsics survive the preprocessor untouched.
	// The compiler itself replaces it with specific machine code.
#if defined(_MSC_VER)
	__debugbreak();
#elif defined(__clang__)
	__builtin_debugtrap();
#elif defined(__GNUC__)
	__builtin_trap();
#else
	std::abort();
#endif // _MSC_VER

}

} // namespace core