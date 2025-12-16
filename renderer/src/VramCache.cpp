#include "renderer/VramCache.hpp"

#include <memory>
#include <limits>

#include "renderer/Buffer.hpp"
#include "renderer/VramUploader.hpp"

namespace renderer
{
	bool IVramCacheEntry::isValid() const noexcept
	{
		return id != std::numeric_limits<size_t>::max();
	}

	bool IVramCacheEntry::isResident()
	{
		return handle.has_value() && handle.value().segment.isValid();
	}

	std::optional<VramSegment*> VramCache::resolve(VramCacheId id) const
	{
		auto it = cache_.find(id);
		if (it == cache_.end())
		{
			return std::nullopt;
		}

		IVramCacheEntry& entry = *it->second;
		if (!entry.isResident())
		{
			return std::nullopt;
		}

		return &entry.handle->segment;
	}

	void VramCache::load(VramCacheId id)
	{
		auto it = cache_.find(id);
		if (it == cache_.end())
		{
			assert("VramCache does not contain that VramCacheId. It is invalid.");
		}

		IVramCacheEntry& entry = *it->second;

		if (!entry.isResident())
		{
			entry.handle = vramUploader_.upload(entry.usage, entry.data(), entry.dataSize());

			while (!entry.isResident())
			{
				evict(entry.usage);
				entry.handle = vramUploader_.upload(entry.usage, entry.data(), entry.dataSize());
				vramUploader_.reclaim(); // reclaim empty pages
			}

			addToLru(entry.usage, entry.id);
		}
		else
		{
			touchLru(entry.usage, entry.id);
		}
	}

	void VramCache::unload(VramCacheId id)
	{
		auto it = cache_.find(id);
		if (it == cache_.end())
		{
			assert(false && "VramCache does not contain that VramCacheId. It is invalid.");
		}

		IVramCacheEntry& entry = *it->second;


		if (entry.isResident())
		{
			// Resets std::optional to std::nullopt, which calls the destructor
			// of VramHandle, which frees space in the heap
			entry.handle.reset();

			removeFromLru(entry.usage, id);
		}
	}

	// Unloads least recently used
	void VramCache::evict(BufferUsage usage)
	{
		if (lru_[usage].list.empty())
		{
			return;
		}

		VramCacheId victimId = lru_[usage].list.back();

		unload(victimId);
	}

	void VramCache::addToLru(BufferUsage usage, VramCacheId id)
	{
		lru_[usage].list.push_front(id);
		lru_[usage].map[id] = lru_[usage].list.begin();
	}

	void VramCache::touchLru(BufferUsage usage, VramCacheId id)
	{
		auto it = lru_[usage].map.find(id);
		if (it == lru_[usage].map.end())
		{
			return;
		}

		lru_[usage].list.splice(lru_[usage].list.begin(), lru_[usage].list, it->second);
	}

	void VramCache::removeFromLru(BufferUsage usage, VramCacheId id)
	{
		auto it = lru_[usage].map.find(id);
		if (it == lru_[usage].map.end())
		{
			return;
		}

		lru_[usage].list.erase(it->second);
		lru_[usage].map.erase(it);
	}
}