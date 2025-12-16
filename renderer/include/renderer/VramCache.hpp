#pragma once

#include <memory>
#include <limits>
#include <span> // already includes <cstddef> for std::byte

#include "renderer/Buffer.hpp"
#include "renderer/VramUploader.hpp"

namespace renderer
{
	using VramCacheId = size_t;

	struct VramCacheEntry
	{
		VramCacheId id = std::numeric_limits<VramCacheId>::max();
		BufferUsage usage{};
		std::optional<VramHandle> handle;

		// VramCacheEntry does not own CPU data.
		// The CPU data referenced by the span (pointer) must outlive
		// the cache entry. Otherwise we get dangling pointers.
		std::span<const std::byte> cpuData;

		VramCacheEntry(VramCacheId id_, BufferUsage usage_,
			std::span<const std::byte> data_) noexcept
			: id(id_) , usage(usage_) , cpuData(data_)
		{
		}

		// Disable copy constructor
		VramCacheEntry(const VramCacheEntry&) = delete;

		// Disable copy assignment
		VramCacheEntry& operator=(const VramCacheEntry&) = delete;

		// Allow move constructor
		VramCacheEntry(VramCacheEntry&&) noexcept = default;

		// Allow move assgiment
		VramCacheEntry& operator=(VramCacheEntry&&) noexcept = default;

		// Accessors
		bool isValid() const noexcept;
		bool isResident() const noexcept;

		// Getters
		std::span<const std::byte> data() const noexcept { return cpuData; }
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
			return create(usage, std::as_bytes(std::span<const T>(data)));
		}

		VramCacheId create(BufferUsage usage, std::span<const std::byte> data);

		std::optional<VramSegment> resolve(VramCacheId id) const;

		void load(VramCacheId id);
		void unload(VramCacheId id);

		// Unloads least recently used
		void evict(BufferUsage usage);

	private:
		void addToLru(BufferUsage usage, VramCacheId id);
		void touchLru(BufferUsage usage, VramCacheId id);
		void removeFromLru(BufferUsage usage, VramCacheId id);

		VramUploader& vramUploader_;

		std::unordered_map<VramCacheId, std::unique_ptr<VramCacheEntry>> cache_;

		VramCacheId nextId_ = 1;

		struct Lru
		{
			// std::move is doubly-linked list. Each node is linked to both
			// its predecessor and successor. We use it because it allows O(1)
			// insertions, removals, and move operations (via splice), which
			// enables fast reordering (which we use for lru).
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