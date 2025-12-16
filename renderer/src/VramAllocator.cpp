#include "renderer/VramAllocator.hpp"

#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/VramHeap.hpp"

namespace renderer
{
	std::optional<VramSegment> VramAllocator::allocate(BufferUsage usage, uint64_t size)
	{
		return heap_.allocate(usage, size);
	}

	void VramAllocator::free(const VramSegment& segment)
	{
		if (!segment.isValid())
		{
			throw std::runtime_error("Attempted to free invalid VramSegment.");
			//return; // already freed
		}

		heap_.free(segment);
	}

	void VramAllocator::write(const VramSegment& segment, std::span<const std::byte> data)
	{
		if (!segment.isValid())
		{
			throw std::runtime_error("Attempted to write to an invalid VramSegment.");
		}

		allocator_.writeBuffer(segment.page->buffer(), segment.offset, data);
	}

	void VramAllocator::reclaim()
	{
		heap_.reclaim();
	}
}