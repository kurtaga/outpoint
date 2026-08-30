#include "graphics/TracyWgpuProfiler.hpp"

#include "core/Log.hpp"
#include "graphics/Device.hpp"
#include "graphics/WgpuInstance.hpp"

namespace graphics
{

void TracyWgpuProfiler::configureDevice(DeviceDescriptor& descriptor)
{
	// Needed for GPU timestamps at all.
	descriptor.optionalFeatures.push_back(wgpu::FeatureName::TimestampQuery);

	// Do not convert GPU clock cycles to nanoseconds,
	// let Tracy calibrate and convert it.
	descriptor.enabledDawnToggles.push_back("disable_timestamp_query_conversion");
	// Do not quantize timestamps.
	// Quantization lowers their precision so attackers cannot read
	// tiny timing differences and thus mitigates timing attacks.
	// Safe to do it in profile builds.
	descriptor.disabledDawnToggles.push_back("timestamp_quantization");
}

TracyWgpuProfiler::TracyWgpuProfiler(WgpuInstance& wgpuInstance, Device& device)
{
	if (!device.hasFeature(wgpu::FeatureName::TimestampQuery))
	{
		OP_LOG_WARN("TimestampQuery unsupported (Gpu profiling disabled)");

		return;
	}

	context_ = TracyWebGPUContext(
		static_cast<wgpu::Instance&>(wgpuInstance).Get(),
		device.wgpu().Get(),
		device.queue().Get());

	static constexpr char name[] = "GPU";
	TracyWebGPUContextName(context_, name, sizeof(name) - 1);
}

TracyWgpuProfiler::~TracyWgpuProfiler()
{
	TracyWebGPUDestroy(context_);
}

// FIXME: these two functions work only because of NVMO,
// which emplaces in-place instead of moving.
// tracy::WebGPUZoneScope has destructor defined,
// meaning move ctor is implicitly deleted.
// And NVMO is not a standard guarantee.
#if defined OP_ENABLE_TRACY
tracy::WebGPUZoneScope TracyWgpuProfiler::beginRenderZone(
	WGPUCommandEncoder encoder, wgpu::RenderPassDescriptor& descriptor)
{
	return tracy::WebGPUZoneScope{ context_, 0, "", 0, "", 0,
		descriptor.label.data, descriptor.label.length, encoder,
		reinterpret_cast<WGPURenderPassDescriptor&>(descriptor),
		/*active=*/context_ != nullptr };
}

tracy::WebGPUZoneScope TracyWgpuProfiler::beginComputeZone(
	WGPUCommandEncoder encoder, wgpu::ComputePassDescriptor& descriptor)
{
	return tracy::WebGPUZoneScope{ context_, 0, "", 0, "", 0,
		descriptor.label.data, descriptor.label.length, encoder,
		reinterpret_cast<WGPUComputePassDescriptor&>(descriptor),
		/*active=*/context_ != nullptr };
}
#endif // OP_ENABLE_TRACY

void TracyWgpuProfiler::collect()
{
	TracyWebGPUCollect(context_);
}

} // namespace graphics
