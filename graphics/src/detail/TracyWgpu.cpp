#include "graphics/detail/TracyWgpu.hpp"

#ifdef OP_ENABLE_TRACY

#include <cstring>

#include <tracy/Tracy.hpp>
#include <client/TracyProfiler.hpp>
#include <common/TracyAlign.hpp>
#include <common/TracyAlloc.hpp>

namespace graphics
{

// TODO: understand better.
void TracyWgpu::ensureContext(std::int64_t firstGpuNs)
{
	if (created_)
	{
		return;
	}

	contextId_ = tracy::GetGpuCtxCounter().fetch_add(1,
		std::memory_order_relaxed);

	auto* item = tracy::Profiler::QueueSerial();
	tracy::MemWrite(&item->hdr.type, tracy::QueueType::GpuNewContext);
	tracy::MemWrite(&item->gpuNewContext.cpuTime, tracy::Profiler::GetTime());
	tracy::MemWrite(&item->gpuNewContext.gpuTime, firstGpuNs);
	tracy::MemWrite(&item->gpuNewContext.thread, static_cast<std::uint32_t>(0));
	tracy::MemWrite(&item->gpuNewContext.period, 1.0f); // ns/tick
	tracy::MemWrite(&item->gpuNewContext.context, contextId_);
	tracy::MemWrite(&item->gpuNewContext.flags, tracy::GpuContextFlags(0));
	tracy::MemWrite(&item->gpuNewContext.type, tracy::GpuContextType::Custom);
	tracy::Profiler::QueueSerialFinish();

	static constexpr char name[] = "Wgpu";
	constexpr std::uint16_t nameLen = sizeof(name) - 1;
	char* namePtr = static_cast<char*>(tracy::tracy_malloc(nameLen));
	std::memcpy(namePtr, name, nameLen);

	auto* nameItem = tracy::Profiler::QueueSerial();
	tracy::MemWrite(&nameItem->hdr.type, tracy::QueueType::GpuContextName);
	tracy::MemWrite(&nameItem->gpuContextNameFat.context, contextId_);
	tracy::MemWrite(&nameItem->gpuContextNameFat.ptr,
		reinterpret_cast<std::uint64_t>(namePtr));
	tracy::MemWrite(&nameItem->gpuContextNameFat.size, nameLen);
	tracy::Profiler::QueueSerialFinish();

	created_ = true;
}

void TracyWgpu::emitZone(std::string_view label,
	std::int64_t beginNs, std::int64_t endNs)
{
	if (!created_)
	{
		return;
	}

	const std::uint16_t queryBegin = nextQueryId_++;
	const std::uint16_t queryEnd = nextQueryId_++;

	const std::uint64_t srcloc = tracy::Profiler::AllocSourceLocation(
		__LINE__, __FILE__, __FUNCTION__, label.data(), label.size());

	const auto emitGpuTime = [this](std::int64_t gpuNs, std::uint16_t queryId)
	{
		auto* item = tracy::Profiler::QueueSerial();
		tracy::MemWrite(&item->hdr.type, tracy::QueueType::GpuTime);
		tracy::MemWrite(&item->gpuTime.gpuTime, gpuNs);
		tracy::MemWrite(&item->gpuTime.queryId, queryId);
		tracy::MemWrite(&item->gpuTime.context, contextId_);
		tracy::Profiler::QueueSerialFinish();
	};

	auto* begin = tracy::Profiler::QueueSerial();
	tracy::MemWrite(&begin->hdr.type,
		tracy::QueueType::GpuZoneBeginAllocSrcLocSerial);
	tracy::MemWrite(&begin->gpuZoneBegin.cpuTime, tracy::Profiler::GetTime());
	tracy::MemWrite(&begin->gpuZoneBegin.srcloc, srcloc);
	tracy::MemWrite(&begin->gpuZoneBegin.thread, tracy::GetThreadHandle());
	tracy::MemWrite(&begin->gpuZoneBegin.queryId, queryBegin);
	tracy::MemWrite(&begin->gpuZoneBegin.context, contextId_);
	tracy::Profiler::QueueSerialFinish();
	emitGpuTime(beginNs, queryBegin);

	auto* end = tracy::Profiler::QueueSerial();
	tracy::MemWrite(&end->hdr.type, tracy::QueueType::GpuZoneEndSerial);
	tracy::MemWrite(&end->gpuZoneEnd.cpuTime, tracy::Profiler::GetTime());
	tracy::MemWrite(&end->gpuZoneEnd.thread, tracy::GetThreadHandle());
	tracy::MemWrite(&end->gpuZoneEnd.queryId, queryEnd);
	tracy::MemWrite(&end->gpuZoneEnd.context, contextId_);
	tracy::Profiler::QueueSerialFinish();
	emitGpuTime(endNs, queryEnd);
}

} // namespace graphics

#else // OP_ENABLE_TRACY

namespace graphics
{

void TracyWgpu::ensureContext(std::int64_t) {} // no-op

void TracyWgpu::emitZone(std::string_view, std::int64_t, std::int64_t) {} // no-op

} // namespace graphics

#endif // OP_ENABLE_TRACY
