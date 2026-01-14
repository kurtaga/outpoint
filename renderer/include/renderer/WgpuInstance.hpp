#pragma once

// NOTE: WebGPU is not hidden (across renderer) behind PIMPL because:
// - WebGPU backend already abstracts D3D12/Vulkan/Metal,
// - users need wgpu:: types for bindgroups, command encoding, etc.
// - hiding it would add complexity without much benefit.
#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class WgpuInstance
{
public:
	WgpuInstance();
	~WgpuInstance();

	// Non-copyable.
	WgpuInstance(const WgpuInstance&) = delete;
	WgpuInstance& operator=(const WgpuInstance&) = delete;

	// Moveable.
	WgpuInstance(WgpuInstance&&) noexcept = default;
	WgpuInstance& operator=(WgpuInstance&&) noexcept = default;

	// Getters
	wgpu::Instance& handle() { return instance_; }
	const wgpu::Instance& handle() const { return instance_; }

private:
	wgpu::Instance instance_;
};

} // namespace renderer
