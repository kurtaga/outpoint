#pragma once

#include <concepts>
#include <cstdint>
#include <unordered_map>
#include <utility>

#include "core/Assert.hpp"
#include "core/Hash.hpp"

namespace core
{

// Types with a core::Hasher<Type> specialization (returns a 64-bit hash).
template<typename Type>
concept Hashable = requires(const Type& value)
{
	{ Hasher<Type>{}(value) } -> std::convertible_to<std::uint64_t>;
};

template<typename ResourceType>
struct Cached
{
	// The key's 64-bit hash; also the cache-map key (see Cache::load). Wide and
	// fixed-width so it never truncates on 32-bit targets like wasm32.
	std::uint64_t id = 0;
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
		const std::uint64_t id = Hasher<KeyType>{}(key);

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
	std::unordered_map<std::uint64_t, Cached<value_type>> map_;
};

} // namespace core