#include "renderer/VramUploader.hpp"

#include <optional>

#include "renderer/Allocator.hpp"
#include "renderer/VramAllocator.hpp"

namespace renderer
{
	VramHandle::~VramHandle()
	{
		deleter(segment);
	}

	VramHandle::VramHandle(VramHandle&& other) noexcept
		: segment(other.segment), deleter(other.deleter)
	{
		other.segment = {};
		other.deleter.allocator = nullptr;
	}

	VramHandle& VramHandle::operator=(VramHandle&& other) noexcept
	{
		if (this != &other)
		{
			// Free old allocation if any
			deleter(segment);

			segment = other.segment;
			deleter = other.deleter;

			other.segment = {};
			other.deleter.allocator = nullptr;
		}

		return *this;
	}

	std::optional<VramHandle> VramUploader::upload(BufferUsage usage, std::span<const std::byte> data)
	{
		std::optional<VramSegment> segmentOpt = vramAllocator_.allocate(usage, data.size_bytes());

		if (!segmentOpt.has_value())
		{
			return std::nullopt;
		}

		VramHandle handle{ vramAllocator_, segmentOpt.value() };
		vramAllocator_.write(handle.get(), data);

		return handle;
	}

	void VramUploader::reclaim()
	{
		vramAllocator_.reclaim();
	}
}