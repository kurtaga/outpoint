#pragma once

#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>

#include "core/Assert.hpp"

namespace graphics
{

template<typename Resource, typename Loader>
class Cache
{
public:
	enum class Id : size_t {};

	template<typename Key, typename... Args>
	[[nodiscard]] Id load(const Key& key, Args&&... args)
	{
		const Id id = static_cast<Id>(std::hash<Key>{}(key));

		if (!map_.contains(id))
		{
			map_.emplace(id, loader_(key, std::forward<Args>(args)...));
		}

		return id;
	}

	[[nodiscard]] const Resource& operator[](Id id) const
	{
		const auto it = map_.find(id);

		OP_CHECK(it != map_.end() && "Unknown cache id");

		return it->second;
	}

private:
	Loader loader_;
	std::unordered_map<Id, Resource> map_;
};

} // namespace graphics
