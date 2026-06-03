#pragma once

#include <string_view>
#include <string>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class ShaderModule;

// Compute pipeline descriptor.
// Much simpler than render pipelines - just shader and layout.
// Non-owning view - caller must keep strings alive during creation.
struct ComputePipelineDesc
{
	const ShaderModule* shaderModule = nullptr;
	std::string_view entryPoint = "main";
	std::string_view label = {};
};

// Thin wrapper around wgpu::ComputePipeline.
// Created via Device::createComputePipeline().
class ComputePipeline
{
public:
	ComputePipeline() = default;
	ComputePipeline(wgpu::ComputePipeline handle, std::string_view label);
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
