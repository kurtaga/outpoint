#pragma once

#include <cstdint>
#include <string_view>

namespace graphics
{

// TODO: wait for new Tracy release that will add support for WebGPU.
// When it arrives, remove this file and probably GpuProfiler class also.

class TracyWgpu
{
public:
	void ensureContext(int64_t firstGpuNs);

	void emitZone(std::string_view label, int64_t beginNs, int64_t endNs);

private:
	uint8_t contextId_ = 0;
	uint16_t nextQueryId_ = 0;
	bool created_ = false;
};

} // namespace graphics
