#pragma once

#include <cstdint>
#include <optional>
#include <span>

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

		std::optional<VramSegment> allocate(BufferUsage usage, uint64_t size);

		void free(const VramSegment& segment);

		void write(const VramSegment& segment, std::span<const std::byte> data);

		template <typename T>
		std::vector<T> read(const VramSegment& segment)
		{
			if (!segment.isValid())
			{
				throw std::runtime_error("Attempted to write from an invalid VramSegment.");
			}

			std::vector<T> out;
			allocator_.readBuffer(segment.page->buffer(), out, segment->offset, segment->size);

			return out;
		}

		void reclaim();

	private:
		Allocator& allocator_;
		VramHeap& heap_;
	};
}