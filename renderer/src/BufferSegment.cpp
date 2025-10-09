#include "renderer/BufferSegment.hpp"

#include "renderer/Buffer.hpp"
#include "renderer/BufferPage.hpp"

namespace renderer
{
	Buffer& BufferSegment::buffer() const
	{ 
		return bufferPage->buffer();
	}

	bool BufferSegment::valid() const noexcept
	{ 
		return bufferPage && size > 0;
	}
}