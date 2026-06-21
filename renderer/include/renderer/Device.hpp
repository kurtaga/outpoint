#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuInstance.hpp"
#include "renderer/BufferSpan.hpp"

namespace renderer
{

class WgpuInstance;

class Device
{
public:
	Device(WgpuInstance& instance);

	~Device() = default;

	// Non-copyable.
	Device(const Device& other) = delete;
	Device& operator=(const Device& other) = delete;

	// Moveable.
	Device(Device&& other)  noexcept = default;
	Device& operator=(Device&& other)  noexcept = default;

	explicit operator wgpu::Device&() noexcept { return device_; }

	[[nodiscard]] wgpu::Buffer createBuffer(
		const wgpu::BufferDescriptor& desc);
	
	[[nodiscard]] wgpu::Texture createTexture(
		const wgpu::TextureDescriptor& desc);

	[[nodiscard]] wgpu::Sampler createSampler(
		const wgpu::SamplerDescriptor& desc);

	[[nodiscard]] wgpu::ShaderModule createShaderModule(
		std::string_view wgslCode,
		std::string_view label = {});

	[[nodiscard]] wgpu::BindGroupLayout createBindGroupLayout(
		std::span<const wgpu::BindGroupLayoutEntry> entries,
		std::string_view label = {});

	[[nodiscard]] wgpu::BindGroup createBindGroup(
		const wgpu::BindGroupLayout& layout,
		std::span<const wgpu::BindGroupEntry> entries,
		std::string_view label = {});

	[[nodiscard]] wgpu::PipelineLayout createPipelineLayout(
		std::span<const wgpu::BindGroupLayout> bindGroupLayouts,
		std::string_view label = {});

	[[nodiscard]] wgpu::RenderPipeline createRenderPipeline(
		const wgpu::RenderPipelineDescriptor& desc);

	[[nodiscard]] wgpu::ComputePipeline createComputePipeline(
		const wgpu::ComputePipelineDescriptor& desc);

	// Create encoder to record GPU commands.
	// Call encoder.Finish() to get CommandBuffer, then Device::submit.
	[[nodiscard]] wgpu::CommandEncoder createCommandEncoder(
		std::string_view label = {}) const;

	void writeBuffer(BufferSpan dst, uint64_t offsetBytes,
		std::span<const std::byte> data);

	void copyBuffer(const wgpu::Buffer& src, uint64_t srcOffsetBytes,
		wgpu::Buffer& dst, uint64_t dstOffsetBytes, uint64_t sizeBytes);

	[[nodiscard]] std::vector<uint8_t> readBuffer(wgpu::Buffer& src,
		uint64_t offset, uint64_t size);

	// Submit recorded command buffers to the GPU queue for execution.
	void submit(std::span<const wgpu::CommandBuffer> commands);

	[[nodiscard]] wgpu::Limits limits() const;

	[[nodiscard]] wgpu::Queue& queue() noexcept { return queue_; }

private:
	void requestDevice(WgpuInstance& instance);

	// TODO: conceptually it is kind of awkward
	// that the device is storing the instance.
	// But it's needed for the async::await.
	WgpuInstance instance_;
	wgpu::Device device_;
	wgpu::Queue queue_;
};

} // namespace renderer
