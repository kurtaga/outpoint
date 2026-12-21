#pragma once

namespace core
{

void assert_fail(
	const char* expr, const char* file, int line, const char* func);

} // namespace core

// "#" is the preprocessor stringification feature.
// It produces a const char* string literal.

// Macros use "::core" (leading ::) to resolve from the global namespace.
// Without it, a local variable or namespace named "core" at the expansion
// site could shadow the real one, since macros expand in the caller's scope.

#ifdef NDEBUG
// Expand to no-op in release.
#define OP_ASSERT(expr) ((void)0)
#else // !NDEBUG
#define OP_ASSERT(expr)                                                        \
	do                                                                         \
	{                                                                          \
		if (!(expr))                                                           \
		{                                                                      \
			::core::assert_fail(#expr, __FILE__, __LINE__, __func__);          \
		}                                                                      \
	} while (0)
#endif // NDEBUG

#define OP_CHECK(expr)                                                         \
	do                                                                         \
	{                                                                          \
		if (!(expr))                                                           \
		{                                                                      \
			::core::assert_fail(#expr, __FILE__, __LINE__, __func__);          \
		}                                                                      \
	} while (0)
