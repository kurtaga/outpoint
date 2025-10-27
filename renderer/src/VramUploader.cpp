#include "renderer/VramUploader.hpp"

#include <optional>

#include "renderer/Allocator.hpp"
#include "renderer/VramAllocator.hpp"

namespace renderer
{
	VramHandle::~VramHandle()
	{
		if (segment.isValid())
		{
			vramAllocator->free(segment);
		}
	}

	VramHandle::VramHandle(VramHandle&& other) noexcept
		: vramAllocator(other.vramAllocator), segment(other.segment)
	{
		other.vramAllocator = nullptr;
		other.segment = {};
	}

	VramHandle& VramHandle::operator=(VramHandle&& other) noexcept
	{
		if (this != &other)
		{
			// Free old allocation if any
			if (segment.isValid() && vramAllocator)
			{
				vramAllocator->free(segment);
			}

			vramAllocator = other.vramAllocator;
			segment = other.segment;

			other.vramAllocator = nullptr;
			other.segment = {};
		}

		return *this;
	}

	std::optional<VramHandle> VramUploader::upload(BufferUsage usage, const void* data, size_t size)
	{
		std::optional<VramSegment> segmentOpt = vramAllocator_.allocate(usage, size);

		if (!segmentOpt.has_value())
		{
			return std::nullopt;
		}

		VramHandle handle{ vramAllocator_, segmentOpt.value() };
		vramAllocator_.write(handle.get(), data, size);

		return handle;
	}

	void VramUploader::reclaim()
	{
		vramAllocator_.reclaim();
	}
}