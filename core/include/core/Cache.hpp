#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>

#include "core/Assert.hpp"

namespace core
{

// Types with std::hash<T> specialization.
template<typename T>
concept Hashable = requires(const T& value)
{
	{ std::hash<T>{}(value) } -> std::convertible_to<std::size_t>;
};

template<typename Resource>
struct Cached
{
	size_t id = 0;
	Resource resource; // this is stored inside the cache.

	const Resource& operator*()  const { return resource; }
	const Resource* operator->() const { return &resource; }
};

// TODO: possibly rename to PersistentCache for clarity.
template<typename Loader>
class Cache
{
public:
	// "typename" keyword says "trust me, it's a type".
	// TODO: understand better when exactly we need it when using templates.
	using value_type = typename Loader::result_type;

	template<Hashable Key, typename... Args>
	[[nodiscard]] const Cached<value_type>& load(const Key& key, Args&&... args)
	{
		const size_t id = std::hash<Key>{}(key);

		auto it = map_.find(id);
		if (it == map_.end())
		{
			it = map_.emplace(id,
				Cached<value_type>{
					id,
					loader_(key, std::forward<Args>(args)...)
				}).first;
		}
		return it->second;
	}

private:
	Loader loader_;
	std::unordered_map<size_t, Cached<value_type>> map_;
};

} // namespace core