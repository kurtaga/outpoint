#include "renderer/BufferAllocator.hpp"

#include "renderer/Device.hpp"

namespace renderer
{

BufferAllocator::BufferAllocator(Device& device, BufferArenaConfig config)
	: device_(device), arena_(device, config)
{
}

std::optional<BufferAllocation> BufferAllocator::allocate(wgpu::BufferUsage usage,
	uint64_t sizeBytes)
{
	std::optional<BufferSegment> segment = arena_.allocate(usage, sizeBytes);

	if (!segment.has_value())
	{
		return std::nullopt;
	}

	return BufferAllocation(*this, *segment);
}

void BufferAllocator::write(const BufferAllocation& allocation,
	std::span<const std::byte> data)
{
	if (!allocation.isValid())
	{
		return;
	}

	const BufferSegment& segment = allocation.segment();

	device_.writeBuffer(segment.page->buffer(), segment.offsetBytes, data);
}

uint64_t BufferAllocator::reclaim()
{
	return arena_.reclaim();
}

void BufferAllocator::free(const BufferSegment& segment)
{
	arena_.free(segment);
}

} // namespace renderer
