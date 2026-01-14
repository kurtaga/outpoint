#pragma once

#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class BindGroupLayout;

// Describes the bind group layouts for a pipeline.
// Each element corresponds to @group(N) in shaders.
struct PipelineLayoutDesc
{
	std::vector<wgpu::BindGroupLayout> bindGroupLayouts;  // group 0..N-1
	std::string label;
};

// Thin wrapper around wgpu::PipelineLayout.
// Created via Device::createPipelineLayout().
// A pipeline layout defines which bind group layouts a pipeline uses.
// Multiple pipelines can share the same layout if they use compatible bindings.
class PipelineLayout
{
public:
	PipelineLayout() = default;
	PipelineLayout(wgpu::PipelineLayout handle, std::string label);
	~PipelineLayout();

	// Non-copyable.
	PipelineLayout(const PipelineLayout& other) = delete;
	PipelineLayout& operator=(const PipelineLayout& other) = delete;

	// Moveable.
	PipelineLayout(PipelineLayout&& other) noexcept;
	PipelineLayout& operator=(PipelineLayout&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(layout_); }

	[[nodiscard]] wgpu::PipelineLayout& handle() { return layout_; }
	[[nodiscard]] const wgpu::PipelineLayout& handle() const { return layout_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::PipelineLayout layout_;
	std::string label_;
};

} // namespace renderer
