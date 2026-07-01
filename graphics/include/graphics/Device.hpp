#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/CommandEncoder.hpp"

namespace graphics
{

class WgpuInstance;

struct DeviceDescriptor
{
	// Device creation aborts if the adapter lacks any.
	std::vector<wgpu::FeatureName> requiredFeatures;
	// Enabled only when the adapter supports them.
	std::vector<wgpu::FeatureName> optionalFeatures;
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

	explicit operator wgpu::Device&() noexcept { return device_; }

	[[nodiscard]] wgpu::Buffer createBuffer(
		const wgpu::BufferDescriptor& descriptor);
	
	[[nodiscard]] wgpu::Texture createTexture(
		const wgpu::TextureDescriptor& descriptor);

	[[nodiscard]] wgpu::Sampler createSampler(
		const wgpu::SamplerDescriptor& descriptor);

	[[nodiscard]] wgpu::ShaderModule createShaderModule(
		const ShaderModuleDescriptor& sourceDescriptor);

	[[nodiscard]] wgpu::BindGroupLayout createBindGroupLayout(
		const BindGroupLayoutDescriptor& descriptor);

	[[nodiscard]] wgpu::BindGroup createBindGroup(
		const BindGroupDescriptor& descriptor);

	[[nodiscard]] wgpu::PipelineLayout createPipelineLayout(
		const PipelineLayoutDescriptor& descriptor);

	[[nodiscard]] wgpu::RenderPipeline createRenderPipeline(
		const wgpu::RenderPipelineDescriptor& descriptor);

	[[nodiscard]] wgpu::ComputePipeline createComputePipeline(
		const wgpu::ComputePipelineDescriptor& desc);

	[[nodiscard]] wgpu::QuerySet createQuerySet(
		const wgpu::QuerySetDescriptor& descriptor);

	// Create encoder to record GPU commands.
	// Call encoder.finish() to get CommandBuffer, then Device::submit.
	[[nodiscard]] CommandEncoder createCommandEncoder(
		wgpu::CommandEncoderDescriptor descriptor) const;

	void writeBuffer(wgpu::Buffer destination, uint64_t offsetBytes,
		std::span<const std::byte> data);

	// Submit recorded command buffers to the GPU queue for execution.
	void submit(std::span<const wgpu::CommandBuffer> commands);

	[[nodiscard]] wgpu::Limits limits() const;

	[[nodiscard]] bool hasFeature(wgpu::FeatureName feature) const;

	[[nodiscard]] wgpu::Queue& queue() noexcept { return queue_; }

private:
	void requestDevice(WgpuInstance& instance,
		const DeviceDescriptor& descriptor);

	wgpu::Device device_;
	wgpu::Queue queue_;
};

} // namespace graphics
