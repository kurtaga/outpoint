#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Buffer.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Sampler.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/ShaderModule.hpp"
#include "renderer/PipelineLayout.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/ComputePipeline.hpp"   

namespace renderer
{

class WgpuInstance;
class Surface;

struct DeviceLimits
{
	// Minimum alignment (in bytes) required when binding a subrange of a
	// uniform/storage buffer (e.g., bindGroupEntry.offset).
	uint64_t minUniformOffsetAlignmentBytes = 0;
	uint64_t minStorageOffsetAlignmentBytes = 0;

	// Maximum allowed buffer size that can be created on this device.
	uint64_t maxBufferSizeBytes = 0;
};

// TODO: I don't know if this should basically be
// the same as limits or what to do with this.
// struct DeviceRequirements
// {
//	
// };

struct DeviceDesc
{
	//DeviceRequirements requirements;
	DeviceLimits requiredLimits = {};
};

class Device
{
public:
	// Ctor for headless mode with no surface.
	// Used for offscreen rendering or compute-only.
	explicit Device(WgpuInstance& instance, const DeviceDesc& desc = {});
	
	Device(WgpuInstance& instance, const Surface& compatibleSurface,
		const DeviceDesc& desc = {});

	~Device() = default;

	// Non-copyable.
	Device(const Device& other) = delete;
	Device& operator=(const Device& other) = delete;

	// Non-moveable.
	Device(Device&& other) = delete;
	Device& operator=(Device&& other) = delete;

	// Buffer
	[[nodiscard]] Buffer createBuffer(const BufferDesc& desc);

	void writeBuffer(Buffer& dst, uint64_t offset, std::span<const std::byte> data);

	void writeBuffer(BufferSpan dst, std::span<const std::byte> data);

	void copyBuffer(const Buffer& src, uint64_t srcOffset, Buffer& dst,
		uint64_t dstOffset, uint64_t size);

	[[nodiscard]] std::vector<uint8_t> readBuffer(Buffer& src, uint64_t offset, uint64_t size);

	// Texture
	[[nodiscard]] Texture createTexture(const TextureDesc& desc);

	// Write pixel data to a specific region of a texture.
	void writeTexture(Texture& dst, std::span<const std::byte> data,
		uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t mipLevel = 0);

	// Sampler
	[[nodiscard]] Sampler createSampler(const SamplerDesc& desc = {});

	// Bind group layouts
	[[nodiscard]] BindGroupLayout createBindGroupLayout(const BindGroupLayoutDesc& desc);

	// Bind group
	[[nodiscard]] BindGroup createBindGroup(const BindGroupLayout& layout, const BindGroupDesc& desc);

	// Shaders
	[[nodiscard]] ShaderModule createShaderModule(const ShaderModuleDesc& desc);

	// Pipeline layout
	[[nodiscard]] PipelineLayout createPipelineLayout(const PipelineLayoutDesc& desc);

	// Pipelines
	// Pass layout = nullptr for auto layout (inferred from shader reflection).
	// Pass explicit layout when sharing layouts across pipelines or for precise control.
	[[nodiscard]] RenderPipeline createRenderPipeline(const RenderPipelineDesc& desc,
		const PipelineLayout* layout = nullptr);

	[[nodiscard]] ComputePipeline createComputePipeline(const ComputePipelineDesc& desc,
		const PipelineLayout* layout = nullptr);

	// Commands
	// Create encoder to record GPU commands. Call encoder.Finish() to get CommandBuffer, then submit().
	[[nodiscard]] wgpu::CommandEncoder createCommandEncoder(const char* label = nullptr);

	// Submit recorded command buffers to the GPU queue for execution.
	void submit(std::span<const wgpu::CommandBuffer> commands);

	// Getters
	[[nodiscard]] const DeviceLimits& limits() const { return limits_; };

	// Raw handle access (needed for interop with passes, surface config, etc.)
	[[nodiscard]] wgpu::Device& handle() noexcept { return device_; }
	[[nodiscard]] wgpu::Queue& queue() noexcept { return queue_; }

private:
	// Initialization helpers (called in sequence by constructors).
	void requestAdapter(WgpuInstance& instance, const Surface* compatibleSurface);
	void requestDevice(WgpuInstance& instance, const DeviceDesc& desc);
	void queryAndStoreLimits();

	wgpu::Adapter adapter_;
	wgpu::Device device_;
	wgpu::Queue queue_;

	DeviceLimits limits_;
};

} // namespace renderer