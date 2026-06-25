#pragma once

// NOTE: WebGPU is not hidden (across graphics) behind PIMPL because:
// - WebGPU backend already abstracts D3D12/Vulkan/Metal,
// - users need wgpu:: types for texture/buffer usages, command encoding, etc.
// - hiding it would add complexity without much benefit.
#include <webgpu/webgpu_cpp.h>

namespace graphics
{

class Surface;
struct SurfaceWindowHandle;

class WgpuInstance
{
public:
	WgpuInstance();

	// Explicitly access wgpu.
	explicit operator wgpu::Instance&() { return instance_; }
	explicit operator const wgpu::Instance&() const { return instance_; }

	[[nodiscard]] Surface createSurface(SurfaceWindowHandle handle);

	[[nodiscard]] wgpu::Adapter requestAdapter();

	void await(wgpu::Future future) const;

	// Non-blocking: fires any completed AllowProcessEvents callbacks (e.g. async
	// buffer maps) and returns immediately. Pump this once per frame.
	void processEvents() const;

private:
	wgpu::Instance instance_;
};

} // namespace graphics
