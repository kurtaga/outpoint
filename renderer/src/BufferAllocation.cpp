#include "renderer/BufferAllocation.hpp"

#include "renderer/BufferAllocator.hpp"

namespace renderer
{

BufferAllocation::BufferAllocation(BufferAllocator& allocator, BufferSegment segment)
	: allocator_(&allocator), segment_(segment)
{
}

BufferAllocation::~BufferAllocation()
{
	if (allocator_ && segment_.isValid())
	{
		allocator_->free(segment_);
	}
}

BufferAllocation::BufferAllocation(BufferAllocation&& other) noexcept
	: allocator_(other.allocator_), segment_(other.segment_)
{
	other.allocator_ = nullptr;
	other.segment_ = {};
}

BufferAllocation& BufferAllocation::operator=(BufferAllocation&& other) noexcept
{
	if (this != &other)
	{
		// Free current allocation if valid.
		if (allocator_ && segment_.isValid())
		{
			allocator_->free(segment_);
		}

		allocator_ = other.allocator_;
		segment_ = other.segment_;

		other.allocator_ = nullptr;
		other.segment_ = {};
	}

	return *this;
}

bool BufferAllocation::isValid() const noexcept
{
	return allocator_ != nullptr && segment_.isValid();
}

Buffer& BufferAllocation::buffer()
{
	return segment_.page->buffer();
}

const Buffer& BufferAllocation::buffer() const
{
	return segment_.page->buffer();
}

BufferSegment BufferAllocation::release() noexcept
{
	BufferSegment released = segment_;

	allocator_ = nullptr;
	segment_ = {};

	return released;
}

} // namespace renderer
