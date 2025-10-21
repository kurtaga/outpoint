#pragma once

#include <cstdint>
#include <optional>

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/VramHeap.hpp"

namespace renderer
{
	class VramAllocator
	{
	public:
		VramAllocator(Allocator& allocator, VramHeap& heap)
			: allocator_(allocator), heap_(heap)
		{
		}

		std::optional<VramSegment> allocate(BufferUsage usage, uint64_t size)
		{
			return heap_.allocate(usage, size);
		}  

		void free(VramSegment& segment)
		{
			if (!segment.isValid())
			{
				throw std::runtime_error("Attempted to free invalid VramSegment.");
				//return; // already freed
			}

			heap_.free(segment);
		}

		void write(VramSegment& segment, const void* data, uint64_t size)
		{
			if (!segment.isValid())
			{
				throw std::runtime_error("Attempted to write to an invalid VramSegment.");
			}

			allocator_.writeBuffer(segment.page->buffer(), data, segment.offset, size);
		}

		template <typename T>
		std::vector<T> read(VramSegment& segment)
		{
			if (!segment.isValid())
			{
				throw std::runtime_error("Attempted to write from an invalid VramSegment.");
			}

			std::vector<T> out;
			allocator_.readBuffer(segment->page->buffer(), out, segment->offset, segment->size);

			return out;
		}

		void reclaim()
		{
			heap_.reclaim();
		}

	private:
		Allocator& allocator_;
		VramHeap& heap_;
	};
}