#pragma once

#include <cassert>

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

#include "renderer/VramHeap.hpp"
#include "renderer/VramCache.hpp"

namespace renderer
{
	struct VramHandle
	{
		VramId id = std::numeric_limits<VramId>::max(); // cache id

		BufferUsage usage;
		uint64_t size;

		bool isValid() const noexcept
		{
			return id != std::numeric_limits<VramId>::max();
		}

	};

	struct VramAccess
	{
		VramSegment* segment = nullptr;
		bool cached = false;
	};

	struct VramSnapshot
	{
		size_t totalHandles = 0;
		size_t activeSegments = 0;

		VramHeapSnapshot heap;
		VramCacheSnapshot cache;
	};

	class Vram
	{
	public:
		Vram(renderer::Allocator& allocator, uint64_t minPageSize, uint64_t maxHeapSize)
			: allocator_(allocator), heap_(allocator, minPageSize, maxHeapSize)
		{
		}

		VramHandle create(renderer::BufferUsage usage, uint64_t size)
		{
			return VramHandle{ nextId_++, usage, size };
		}

		VramAccess get(VramHandle handle)
		{
			// Cache lookup
			VramSegment* cachedSegment = cache_.get(handle.usage, handle.id);

			if (cachedSegment)
			{
				return VramAccess{ cachedSegment, true }; // in cache
			}

			// Not in cache

			// Try direct allocation
			std::optional<VramSegment> newSegmentOpt = heap_.allocate(handle.usage, handle.size);

			if (newSegmentOpt.has_value())
			{
				// Successful allocation

				VramSegment newSegment = newSegmentOpt.value();

				segments_.emplace(handle.id, std::move(newSegment));

				cache_.insert(handle.usage, handle.id, &segments_[handle.id]);

				return VramAccess{ &segments_[handle.id], false };
			}

			// Can't allocate, evict least recently used
			while (true)
			{
				std::optional<VramId> evictedIdOpt = cache_.evict(handle.usage);

				if (evictedIdOpt.has_value())
				{
					VramId evictedId = evictedIdOpt.value();

					auto it = segments_.find(evictedId);
					if (it != segments_.end())
					{
						auto& evictedSegment = it->second;

						heap_.free(evictedSegment); // free first, while segment is valid
						segments_.erase(evictedId); // then remove from map
					}
				}
				else
				{
					// Nothing to evict from cache, but still we could not
					// allocate, some serious error going on.
					throw std::runtime_error("Nothing left to evict from Vram");
				}

				std::optional<VramSegment> retrySegmentOpt = heap_.allocate(handle.usage, handle.size);

				if (retrySegmentOpt.has_value())
				{
					// Successful allocation

					VramSegment retrySegment = retrySegmentOpt.value();

					segments_.emplace(handle.id, std::move(retrySegment));

					cache_.insert(handle.usage, handle.id, &segments_[handle.id]);

					return VramAccess{ &segments_[handle.id], false };
				}
			}
		}

		void write(const VramHandle& handle, const void* data, uint64_t size)
		{
			const VramSegment* segment = resolve(handle);

			if (segment)
			{
				allocator_.writeBuffer(segment->page->buffer(), data, segment->offset, size);
			}
			else
			{
				// assert?
			}
		}

		void release(const VramHandle& handle)
		{
			cache_.remove(handle.usage, handle.id);

			auto it = segments_.find(handle.id);
			if (it != segments_.end())
			{
				heap_.free(it->second);
				segments_.erase(handle.id);
			};
		}

		const VramSegment* resolve(const VramHandle& handle) const
		{
			auto it = segments_.find(handle.id);
			if (it == segments_.end())
			{
				return nullptr; // not resident (was evicted or never allocated)
			}

			const VramSegment& segment = it->second;

			if (!segment.isValid())
			{
				return nullptr;
			}

			return &segment;
		}

		void tick()
		{
			cache_.tick();
		}

		void cleanup()
		{
			heap_.cleanup();
		}

		VramSnapshot snapshot()
		{
			VramSnapshot snap{};

			snap.totalHandles = nextId_; // TODO: currently incorrect, due to release - reuse ids?
			snap.activeSegments = segments_.size();

			snap.heap = heap_.snapshot();
			snap.cache = cache_.snapshot();

			return snap;
		}

	private:
		renderer::Allocator& allocator_;

		renderer::VramHeap heap_;

		size_t nextId_ = 0;

		std::unordered_map<VramId, VramSegment> segments_;

		renderer::VramCache cache_;
	};
}