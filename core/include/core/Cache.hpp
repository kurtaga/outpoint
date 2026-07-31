#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>

#include "core/Assert.hpp"
#include "core/Hash.hpp"

namespace core
{

template<typename ResourceType>
struct Cached
{
	std::size_t id = 0;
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
	using resource_type = typename LoaderType::result_type;

	template<Hashable KeyType, typename... Args>
	[[nodiscard]] const Cached<resource_type>& load(const KeyType& key,
		Args&&... args)
	{
		const std::uint64_t hash = Hasher<KeyType>{}(key);

		auto it = map_.find(hash);
		if (it == map_.end())
		{
			it = map_.emplace(hash,
				Cached<resource_type>{
					nextId_++,
					loader_(key, std::forward<Args>(args)...)
				}).first;
		}
		return it->second;
	}

private:
	LoaderType loader_;

	std::size_t nextId_ = 0;

	std::unordered_map<std::uint64_t, Cached<resource_type>> map_;
};

} // namespace core