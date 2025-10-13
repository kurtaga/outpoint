#pragma once

#include <cassert>

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

#include "renderer/VramHeap.hpp"
#include "renderer/VramResidency.hpp"

namespace renderer
{
	struct VramHandle
	{
		VramResidencyId id = std::numeric_limits<VramResidencyId>::max(); // cache id

		BufferUsage usage;
		uint64_t size;

		bool isValid() const noexcept
		{
			return id != std::numeric_limits<VramResidencyId>::max();
		}
	};

	struct VramAccess
	{
		VramSegment* segment = nullptr;
		bool cached = false;
	};

	struct VramSnapshot
	{
		size_t numberOfHandles = 0;

		VramHeapSnapshot heap;
		VramResidencySnapshot residency;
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

		void remove(const VramHandle& handle)
		{
			VramSegment* segment = residency_.find(handle.usage, handle.id);
			if (segment)
			{
				heap_.free(*segment);
				residency_.remove(handle.usage, handle.id);
			}
		}

		VramSegment* resolve(const VramHandle& handle)
		{
			return residency_.find(handle.usage, handle.id);
		}

		bool isResident(const VramHandle& handle) noexcept
		{
			return resolve(handle) != nullptr;
		}

		void write(const VramHandle& handle, const void* data, uint64_t size)
		{
			VramAccess access = ensureResident(handle);
			assert(access.segment && "Failed to ensure VRAM residency before write.");

			allocator_.writeBuffer(access.segment->page->buffer(), data, access.segment->offset, size);
		}

		template <typename T>
		std::vector<T> read(const VramHandle& handle)
		{
			VramSegment* segment = resolve(handle);
			if (!segment)
			{
				throw std::runtime_error("Cannot read VRAM handle, not resident.");
			}

			Buffer& buffer = segment->page->buffer();

			std::vector<T> out;
			allocator_.readBuffer(buffer, out, segment->offset, segment->size);

			return out;
		}

		template <typename T>
		std::vector<T> read(const VramSegment* segment)
		{
			if (!segment)
			{
				throw std::runtime_error("Cannot read VRAM handle, not resident.");
			}

			Buffer& buffer = segment->page->buffer();

			std::vector<T> out;
			allocator_.readBuffer(buffer, out, segment->offset, segment->size);

			return out;
		}

		void tick()
		{
			residency_.tick();
		}

		void cleanup()
		{
			heap_.cleanup();
		}

		VramSnapshot snapshot()
		{
			VramSnapshot snap{};

			snap.numberOfHandles = nextId_; // TODO: currently incorrect, due to release - reuse ids?

			snap.heap = heap_.snapshot();
			snap.residency = residency_.snapshot();

			return snap;
		}

	private:
		VramAccess ensureResident(const VramHandle& handle)
		{
			// Lookup in residency
			VramSegment* residentSegment = residency_.find(handle.usage, handle.id);
			if (residentSegment)
			{
				return VramAccess{ residentSegment, true };
			}

			// Try to allocate new segment
			std::optional<VramSegment> newSegment = heap_.allocate(handle.usage, handle.size);
			if (newSegment)
			{
				residency_.add(handle.usage, handle.id, std::move(*newSegment));

				return VramAccess{ residency_.find(handle.usage, handle.id), false };
			}

			// Allocation failed: evict and retry
			while (true)
			{
				std::optional<std::pair<VramResidencyId, VramSegment>> evicted = residency_.evict(handle.usage);
				if (!evicted.has_value())
				{
					throw std::runtime_error("Nothing left to evict from Vram.");
				}

				heap_.free(evicted->second);

				newSegment = heap_.allocate(handle.usage, handle.size);
				if (newSegment)
				{
					residency_.add(handle.usage, handle.id, std::move(*newSegment));

					return { residency_.find(handle.usage, handle.id), false };
				}
			}
		}

		renderer::Allocator& allocator_;

		size_t nextId_ = 0;

		renderer::VramHeap heap_;
		renderer::VramResidency residency_;
	};
}