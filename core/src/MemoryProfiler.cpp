// TODO: in the future probably make a complete custom memory allocator?

#ifdef OP_ENABLE_TRACY

#include <cstddef>
#include <cstdlib>
#include <new>

#include <tracy/Tracy.hpp>

// TODO: understand better.

void* operator new(std::size_t size)
{
	void* ptr = std::malloc(size != 0 ? size : 1);
	if (!ptr)
	{
		throw std::bad_alloc{};
	}

	TracySecureAlloc(ptr, size);
	return ptr;
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
	const auto align = static_cast<std::size_t>(alignment);
	const std::size_t rounded = (size + align - 1) & ~(align - 1);
	void* ptr = std::aligned_alloc(align, rounded != 0 ? rounded : align);
	if (!ptr)
	{
		throw std::bad_alloc{};
	}

	TracySecureAlloc(ptr, size);

	return ptr;
}

void operator delete(void* ptr) noexcept
{
	TracySecureFree(ptr);
	std::free(ptr);
}

void operator delete(void* ptr, std::align_val_t) noexcept
{
	// std::free handles aligned_alloc allocations too.
	TracySecureFree(ptr);

	std::free(ptr);
}

#endif // OP_ENABLE_TRACY