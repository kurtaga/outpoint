#pragma once

#include <memory>
#include <limits>

#include "renderer/Buffer.hpp"
#include "renderer/VramUploader.hpp"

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

		// Accessors
		bool isValid() const noexcept;
		bool isResident();

		// Virtual accessors
		virtual const void* data()  const noexcept = 0;
		virtual size_t dataSize() const noexcept = 0; // byte size
	};

	template <typename T>
	struct VramCacheEntry : IVramCacheEntry
	{
		// TODO: shared_ptr? What if the reference becomes dangling?
		const std::vector<T>& cpuData;

		VramCacheEntry(VramCacheId id_, BufferUsage usage_,
			const std::vector<T>& data_)
			: IVramCacheEntry(id_, usage_), cpuData(data_)
		{
		}

		// Accessors
		const void* data() const noexcept
		{
			return cpuData.data();
		}

		size_t dataSize() const noexcept
		{
			return cpuData.size() * sizeof(T);
		}
	};

	class VramCache
	{
	public:
		explicit VramCache(VramUploader& vramUploader)
			: vramUploader_(vramUploader)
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

		std::optional<VramSegment*> resolve(VramCacheId id) const;

		void load(VramCacheId id);
		void unload(VramCacheId id);

		// Unloads least recently used
		void evict(BufferUsage usage);

	private:
		void addToLru(BufferUsage usage, VramCacheId id);
		void touchLru(BufferUsage usage, VramCacheId id);
		void removeFromLru(BufferUsage usage, VramCacheId id);

		VramUploader& vramUploader_;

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