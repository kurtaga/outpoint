#pragma once

#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class ShaderModule;

// Compute pipeline descriptor.
// Much simpler than render pipelines - just shader and layout.
struct ComputePipelineDesc
{
	const ShaderModule* module = nullptr;
	std::string entryPoint = "main";
	std::string label;
};

// Thin wrapper around wgpu::ComputePipeline.
// Created via Device::createComputePipeline().
class ComputePipeline
{
public:
	ComputePipeline() = default;
	ComputePipeline(wgpu::ComputePipeline handle, std::string label);
	~ComputePipeline();

	// Non-copyable.
	ComputePipeline(const ComputePipeline& other) = delete;
	ComputePipeline& operator=(const ComputePipeline& other) = delete;

	// Moveable.
	ComputePipeline(ComputePipeline&& other) noexcept;
	ComputePipeline& operator=(ComputePipeline&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(pipeline_); }

	[[nodiscard]] wgpu::ComputePipeline& handle() { return pipeline_; }
	[[nodiscard]] const wgpu::ComputePipeline& handle() const { return pipeline_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::ComputePipeline pipeline_;
	std::string label_;
};

} // namespace renderer
