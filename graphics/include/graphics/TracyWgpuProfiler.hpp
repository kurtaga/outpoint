#pragma once

// webgpu_cpp.h defines WGPU_DAWN_TOGGLES_DESCRIPTOR_INIT,
// which TracyWebGPU.hpp needs to select its Dawn back-end,
// so this include order matters.
#include <webgpu/webgpu_cpp.h>

#include <tracy/TracyWebGPU.hpp>

namespace graphics
{

class Device;
class WgpuInstance;
struct DeviceDescriptor;

class TracyWgpuProfiler
{
public:
	static void configureDevice(DeviceDescriptor& descriptor);

	TracyWgpuProfiler(WgpuInstance& wgpuInstance, Device& device);

	~TracyWgpuProfiler();

	TracyWgpuProfiler(const TracyWgpuProfiler&) = delete;
	TracyWgpuProfiler& operator=(const TracyWgpuProfiler&) = delete;

#if defined OP_ENABLE_TRACY
	[[nodiscard]] tracy::WebGPUZoneScope beginRenderZone(
		WGPUCommandEncoder encoder, wgpu::RenderPassDescriptor& descriptor);

	[[nodiscard]] tracy::WebGPUZoneScope beginComputeZone(
		WGPUCommandEncoder encoder, wgpu::ComputePassDescriptor& descriptor);
#endif // OP_ENABLE_TRACY

	void collect();

private:
	TracyWebGPUCtx context_ = nullptr;
};

} // namespace graphics
