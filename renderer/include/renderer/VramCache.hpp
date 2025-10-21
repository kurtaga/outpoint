#pragma once

#include <memory>

#include "renderer/Buffer.hpp"
#include "renderer/Vram.hpp"

namespace renderer
{
	using VramCacheId = size_t;

	struct IVramCacheEntry
	{
		VramCacheId id = std::numeric_limits<size_t>::max();
		BufferUsage usage;
		std::optional<VramHandle> handle;

		virtual ~IVramCacheEntry() = default;

		IVramCacheEntry(VramCacheId id_, BufferUsage usage_)
			: id(id_), usage(usage_)
		{
		}

		// Disable copy constructor
		IVramCacheEntry(const IVramCacheEntry&) = delete;
		
		// Disable copy assignment
		IVramCacheEntry& operator=(const IVramCacheEntry&) = delete;

		// Allow move constructor
		IVramCacheEntry(IVramCacheEntry&&) noexcept = default;
		
		// Allow move assgiment
		IVramCacheEntry& operator=(IVramCacheEntry&&) noexcept = default;

		bool isValid() const noexcept
		{
			return id != std::numeric_limits<size_t>::max();
		}

		bool isResident()
		{
			return handle.has_value() && handle.value().segment.isValid();
		}

		virtual const void* data()  const noexcept = 0;
		virtual size_t dataSize() const noexcept = 0; // byte size
	};

	template <typename T>
	struct VramCacheEntry : IVramCacheEntry
	{
		const std::vector<T>& cpuData;

		VramCacheEntry(VramCacheId id_, BufferUsage usage_, const std::vector<T>& data_)
			: IVramCacheEntry(id_, usage_), cpuData(data_)
		{
		}

		const void* data() const noexcept override
		{
			return cpuData.data();
		}

		size_t dataSize() const noexcept override
		{
			return cpuData.size() * sizeof(T);
		}
	};

	class VramCache
	{
	public:
		explicit VramCache(Vram& vram)
			: vram_(vram)
		{
		}

		template <typename T>
		VramCacheId create(BufferUsage usage, const std::vector<T>& data)
		{
			VramCacheId id = nextId_++;

			auto entry = std::make_unique<VramCacheEntry<T>>(id, usage, data);

			cache_[id] = std::move(entry);

			return id; 
		}

		std::optional<VramSegment*> resolve(VramCacheId id) const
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

		void load(VramCacheId id)
		{
			auto it = cache_.find(id);
			if (it == cache_.end())
			{
				assert("VramCache does not contain that VramCacheId. It is invalid.");
			}

			IVramCacheEntry& entry = *it->second;

			if (!entry.isResident())
			{
				entry.handle = vram_.upload(entry.usage, entry.data(), entry.dataSize());

				while (!entry.isResident())
				{
					evict(entry.usage);
					entry.handle = vram_.upload(entry.usage, entry.data(), entry.dataSize());
					vram_.reclaim(); // reclaim empty pages
				}

				addToLru(entry.usage, entry.id);
			}
			else
			{
				touchLru(entry.usage, entry.id);
			}
		}

		void unload(VramCacheId id)
		{
			auto it = cache_.find(id);
			if (it == cache_.end())
			{
				assert("VramCache does not contain that VramCacheId. It is invalid.");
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
		void evict(BufferUsage usage)
		{
			if (lru_[usage].list.empty())
			{
				return;
			}

			VramCacheId victimId = lru_[usage].list.back();

			unload(victimId);
		}

	private:
		void addToLru(BufferUsage usage, VramCacheId id)
		{
			lru_[usage].list.push_front(id);
			lru_[usage].map[id] = lru_[usage].list.begin();
		}

		void touchLru(BufferUsage usage, VramCacheId id)
		{
			auto it = lru_[usage].map.find(id);
			if (it == lru_[usage].map.end())
			{
				return;
			}

			lru_[usage].list.splice(lru_[usage].list.begin(), lru_[usage].list, it->second);
		}

		void removeFromLru(BufferUsage usage, VramCacheId id)
		{
			auto it = lru_[usage].map.find(id);
			if (it == lru_[usage].map.end())
			{
				return;
			}

			lru_[usage].list.erase(it->second);
			lru_[usage].map.erase(it);
		}

		Vram& vram_;

		std::unordered_map<VramCacheId, std::unique_ptr<IVramCacheEntry>> cache_;

		VramCacheId nextId_ = 1;

		struct Lru
		{
			// std::move is doubly-linked list. Each node is linked to both
			// its predecessor and successor. We use it because it allows O(1)
			// insertions, removals, and move operations (via splice), which
			// enables fast reordering (which we use for lru).
			// Loaded list is separate for each buffer usage.
			std::list<VramCacheId> list;
		
			// Fast hash map for lookup by resource key (e.g., asset name or Id).
			// Stores an iterator into queue so we can directly move elements
			// to the front (most recently used) in O(1).
			// Without this map, finding an element to move would require O(n) search.
			std::unordered_map<VramCacheId, std::list<VramCacheId>::iterator> map;
		};

		// Least recently used for each separate usage
		std::unordered_map<BufferUsage, Lru> lru_;
	};
}