#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>

#include "core/Assert.hpp"

namespace core
{

// Types with std::hash<Type> specialization.
template<typename Type>
concept Hashable = requires(const Type& value)
{
	{ std::hash<Type>{}(value) } -> std::convertible_to<std::size_t>;
};

template<typename ResourceType>
struct Cached
{
	size_t id = 0;
	ResourceType resource; // this is stored inside the cache.

	const ResourceType& operator*()  const { return resource; }
	const ResourceType* operator->() const { return &resource; }
};

// TODO: possibly rename to PersistentCache for clarity.
template<typename LoaderType>
class Cache
{
public:
	// "typename" keyword says "trust me, it's a type".
	// TODO: understand better when exactly we need it when using templates.
	using value_type = typename LoaderType::result_type;

	template<Hashable KeyType, typename... Args>
	[[nodiscard]] const Cached<value_type>& load(const KeyType& key, Args&&... args)
	{
		const size_t id = std::hash<KeyType>{}(key);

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
	LoaderType loader_;
	std::unordered_map<size_t, Cached<value_type>> map_;
};

} // namespace core