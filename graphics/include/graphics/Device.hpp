#pragma once

#include <span>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/Resource.hpp"

namespace graphics
{
class WgpuInstance;

struct DeviceDescriptor
{
	// Device creation aborts if the adapter lacks any.
	std::vector<wgpu::FeatureName> requiredFeatures;
	// Enabled only when the adapter supports them.
	std::vector<wgpu::FeatureName> optionalFeatures;
	// Internal Dawn toggles, unlike features,
	// they are not part of the WebGPU specification.
	std::vector<const char*> enabledDawnToggles;
	std::vector<const char*> disabledDawnToggles;
};

class Device
{
public:
	explicit Device(WgpuInstance& instance,
		const DeviceDescriptor& descriptor = {});

	~Device() = default;

	// Non-copyable.
	Device(const Device& other) = delete;
	Device& operator=(const Device& other) = delete;

	// Moveable.
	Device(Device&& other)  noexcept = default;
	Device& operator=(Device&& other)  noexcept = default;

	[[nodiscard]] Resource<wgpu::Buffer> createBuffer(
		const wgpu::BufferDescriptor& descriptor) const;
	
	[[nodiscard]] Resource<wgpu::Texture> createTexture(
		const wgpu::TextureDescriptor& descriptor) const;

	[[nodiscard]] Resource<wgpu::Sampler> createSampler(
		const wgpu::SamplerDescriptor& descriptor) const;

	[[nodiscard]] wgpu::ShaderModule createShaderModule(
		const ShaderModuleDescriptor& sourceDescriptor) const;

	[[nodiscard]] wgpu::BindGroupLayout createBindGroupLayout(
		const BindGroupLayoutDescriptor& descriptor) const;

	[[nodiscard]] wgpu::BindGroup createBindGroup(
		const BindGroupDescriptor& descriptor) const;

	[[nodiscard]] wgpu::PipelineLayout createPipelineLayout(
		const PipelineLayoutDescriptor& descriptor) const;

	[[nodiscard]] wgpu::RenderPipeline createRenderPipeline(
		const RenderPipelineDescriptor& descriptor) const;

	[[nodiscard]] wgpu::ComputePipeline createComputePipeline(
		const ComputePipelineDescriptor& descriptor) const;

	[[nodiscard]] wgpu::QuerySet createQuerySet(
		const wgpu::QuerySetDescriptor& descriptor) const;

	// Create encoder to record GPU commands.
	// Call encoder.finish() to get CommandBuffer, then Device::submit.
	// profiler (borrowed, may be null) is stamped into the encoder so its passes
	// can place GPU zones on Tracy's timeline.
	[[nodiscard]] CommandEncoder createCommandEncoder(
		wgpu::CommandEncoderDescriptor descriptor,
		TracyWgpuProfiler* profiler = nullptr) const;

	void writeBuffer(wgpu::Buffer destination, std::uint64_t offsetBytes,
		std::span<const std::byte> data) const;

	// Submit recorded command buffers to the GPU queue for execution.
	void submit(std::span<const wgpu::CommandBuffer> commands) const;

	[[nodiscard]] wgpu::Limits limits() const;

	[[nodiscard]] bool hasFeature(wgpu::FeatureName feature) const;

	[[nodiscard]] const wgpu::Queue& queue() const noexcept { return queue_; }

	[[nodiscard]] const wgpu::Device& wgpu() const noexcept { return device_; }

	[[nodiscard]] const wgpu::Adapter& adapter() const { return adapter_; }

private:
	void requestDevice(WgpuInstance& instance,
		const DeviceDescriptor& descriptor);

	wgpu::Adapter adapter_;
	wgpu::Device device_;
	wgpu::Queue queue_;
};

} // namespace graphics
