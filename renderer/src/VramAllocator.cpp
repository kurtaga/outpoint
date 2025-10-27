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

	void VramAllocator::free(VramSegment& segment)
	{
		if (!segment.isValid())
		{
			throw std::runtime_error("Attempted to free invalid VramSegment.");
			//return; // already freed
		}

		heap_.free(segment);
	}

	void VramAllocator::write(VramSegment& segment, const void* data, uint64_t size)
	{
		if (!segment.isValid())
		{
			throw std::runtime_error("Attempted to write to an invalid VramSegment.");
		}

		allocator_.writeBuffer(segment.page->buffer(), data, segment.offset, size);
	}

	void VramAllocator::reclaim()
	{
		heap_.reclaim();
	}
}