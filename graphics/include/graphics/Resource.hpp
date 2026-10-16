#pragma once

#include <atomic>
#include <cstdint>

namespace graphics
{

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

	[[nodiscard]] std::uint64_t id() const noexcept { return id_; }

private:
	static inline std::atomic<std::uint64_t> nextId_{ 1 };

	std::uint64_t id_ = 0; // default constructed resource has id equal to 0
	ResourceType resource_;
};

} // namespace graphics