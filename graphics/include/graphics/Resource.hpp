
#pragma once

#include <atomic>
#include <cstdint>

namespace graphics
{

// Type alias "using ResourceId = std::uint64_t" would silently
// allow comparing ResourceId to any other integer.
// This is why we do a strong type rather than an alias.
struct ResourceId
{
	std::uint64_t value = 0;

	bool operator==(const ResourceId&) const = default;
};

template<typename ResourceType>
class Resource
{
public:
	Resource() = default;

	explicit Resource(ResourceType resource)
		: id_{ nextId_.fetch_add(1, std::memory_order_relaxed) },
		resource_{ resource }
	{
	}

	operator const ResourceType&() const { return resource_; }

	const ResourceType* operator->() const { return &resource_; }

	explicit operator bool() const noexcept
	{
		return static_cast<bool>(resource_);
	}

	[[nodiscard]] ResourceId id() const noexcept { return id_; }

private:
	static inline std::atomic<std::uint64_t> nextId_{ 1 };

	ResourceId id_; // default constructed resource has id equal to 0
	ResourceType resource_;
};

} // namespace graphics