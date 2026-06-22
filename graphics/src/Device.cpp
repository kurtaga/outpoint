#include "graphics/Device.hpp"

#include <iostream>
#include <cstring>
#include <utility>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "graphics/WgpuInstance.hpp"
#include "graphics/Surface.hpp"

namespace graphics
{

Device::Device(WgpuInstance& instance)
	: instance_(instance)
{
	requestDevice(instance);
}

wgpu::Buffer Device::createBuffer(const wgpu::BufferDescriptor& desc)
{
	OP_LOG_TRACE("creating buffer '{}'",
		std::string_view(desc.label));

	return device_.CreateBuffer(&desc);
}

wgpu::Texture Device::createTexture(const wgpu::TextureDescriptor& desc)
{
	OP_LOG_TRACE("creating texture '{}'",
		std::string_view(desc.label));

	return device_.CreateTexture(&desc);
}

wgpu::Sampler Device::createSampler(const wgpu::SamplerDescriptor& desc)
{
	OP_LOG_TRACE("creating sampler '{}'",
		std::string_view(desc.label));

	return device_.CreateSampler(&desc);
}

wgpu::ShaderModule Device::createShaderModule(
	const ShaderModuleDescriptor& sourceDescriptor)
{
	OP_LOG_TRACE("creating shader module '{}'", sourceDescriptor.label);

	const wgpu::ShaderSourceWGSL wgslSource{
		wgpu::ShaderSourceWGSL::Init{
			.code = std::string_view(sourceDescriptor.code)
		}
	};

	const wgpu::ShaderModuleDescriptor desc{
		.nextInChain = &wgslSource,
		.label = sourceDescriptor.label,
	};

	return device_.CreateShaderModule(&desc);
}

wgpu::BindGroupLayout Device::createBindGroupLayout(
	const BindGroupLayoutDescriptor& descriptor)
{
	OP_LOG_TRACE("creating bind group layout '{}'", descriptor.label);

	wgpu::BindGroupLayoutDescriptor desc{
		.label = descriptor.label,
		.entryCount = descriptor.entries.size(),
		.entries = descriptor.entries.data(),
	};

	return device_.CreateBindGroupLayout(&desc);
}

wgpu::BindGroup Device::createBindGroup(
	const BindGroupDescriptor& descriptor)
{
	OP_LOG_TRACE("creating bind group '{}'", descriptor.label);

	wgpu::BindGroupDescriptor desc{
		.label = descriptor.label,
		.layout = descriptor.layout,
		.entryCount = descriptor.entries.size(),
		.entries = descriptor.entries.data(),
	};

	return device_.CreateBindGroup(&desc);
}

wgpu::PipelineLayout Device::createPipelineLayout(
	const PipelineLayoutDescriptor& descriptor)
{
	OP_LOG_TRACE("creating pipeline layout '{}'", descriptor.label);

	wgpu::PipelineLayoutDescriptor desc{
		.label = descriptor.label,
		.bindGroupLayoutCount = descriptor.bindGroupLayouts.size(),
		.bindGroupLayouts = descriptor.bindGroupLayouts.data(),
	};

	return device_.CreatePipelineLayout(&desc);
}

wgpu::RenderPipeline Device::createRenderPipeline(
	const wgpu::RenderPipelineDescriptor& descriptor)
{
	OP_LOG_TRACE("creating render pipeline '{}'",
		std::string_view(descriptor.label));

	return device_.CreateRenderPipeline(&descriptor);
}

wgpu::ComputePipeline Device::createComputePipeline(
	const wgpu::ComputePipelineDescriptor& desc)
{
	OP_LOG_TRACE("creating compute pipeline '{}'",
		std::string_view(desc.label));

	return device_.CreateComputePipeline(&desc);
}

wgpu::CommandEncoder Device::createCommandEncoder(
	std::string_view label) const
{

	wgpu::CommandEncoderDescriptor desc{};
	desc.label = label;

	return device_.CreateCommandEncoder(&desc);
}

void Device::writeBuffer(BufferSpan dst, uint64_t offsetBytes,
	std::span<const std::byte> data)
{
	OP_CHECK(data.size_bytes() + offsetBytes <= dst.sizeBytes &&
		"Buffer overflow");

	// queue_.WriteBuffer() handles staging internally:
	// 1. allocates internal staging buffer,
	// 2. copies data to staging,
	// 3. enqueues GPU copy from staging to dst.
	// Convenient but not optimal for large/frequent uploads.
	queue_.WriteBuffer(
		dst.buffer,
		dst.offsetBytes + offsetBytes,
		data.data(),
		data.size_bytes()
		);
}

void Device::copyBuffer(const wgpu::Buffer& src, uint64_t srcOffsetBytes,
	wgpu::Buffer& dst, uint64_t dstOffsetBytes, uint64_t sizeBytes)
{
	// src needs CopySrc usage, dst needs CopyDst usage.
	auto encoder = createCommandEncoder("copy");
	encoder.CopyBufferToBuffer(src, srcOffsetBytes,
		dst, dstOffsetBytes, sizeBytes);

	wgpu::CommandBuffer commands = encoder.Finish();
	submit({ &commands, 1 });
}

std::vector<uint8_t> Device::readBuffer(wgpu::Buffer& src, uint64_t offset,
	uint64_t size)
{
	// NOTE: Blocking operation, stalls CPU until GPU work completes.
	// Only use for debugging or infrequent readback.
	wgpu::Buffer* bufferToMap = &src;
	wgpu::Buffer staging;

	// Gpu buffers aren't Cpu-readable, need a staging buffer.
	if ((src.GetUsage() & wgpu::BufferUsage::MapRead) == 0)
	{
		staging = createBuffer(wgpu::BufferDescriptor{
			.label = "staging",
			.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst,
			.size = size,
		});
		copyBuffer(src, offset, staging, 0, size);
		bufferToMap = &staging;
		offset = 0;
	}

	// Block until mapping completes.
	wgpu::Future future = bufferToMap->MapAsync(
		wgpu::MapMode::Read, offset, size,
		wgpu::CallbackMode::WaitAnyOnly,
		[&](wgpu::MapAsyncStatus status, wgpu::StringView message)
		{
			OP_CHECK(status == wgpu::MapAsyncStatus::Success);
		});

	instance_.await(future);

	// Copy mapped data out.
	const void* mappedData = bufferToMap->GetConstMappedRange(offset, size);
	OP_CHECK(mappedData && "GetConstMappedRange returned null");

	std::vector<uint8_t> result(size);

	std::memcpy(result.data(), mappedData, size);

	bufferToMap->Unmap();

	return result;
}

void Device::submit(std::span<const wgpu::CommandBuffer> commands)
{
	queue_.Submit(commands.size(), commands.data());
}

wgpu::Limits Device::limits() const
{
	// Query the actual limits of the device we got.
	// These may differ from what we requested
	// (we get at least what we asked for).
	wgpu::Limits limits{};
	device_.GetLimits(&limits);

	return limits;
}

void Device::requestDevice(WgpuInstance& instance)
{
	wgpu::Adapter adapter = instance.requestAdapter();

	// The device is the logical connection to the Gpu.
	// Currently, we request the max limits the adapter supports,
	// but you could request only what you need.
	wgpu::Limits adapterLimits{};
	adapter.GetLimits(&adapterLimits);

	wgpu::DeviceDescriptor deviceDesc{};
	deviceDesc.requiredLimits = &adapterLimits;

	// Set up error callback.
	deviceDesc.SetUncapturedErrorCallback(
		[](const wgpu::Device& device, wgpu::ErrorType type,
			wgpu::StringView message)
		{
			OP_LOG_ERROR("Wgpu error [{}]: {}", static_cast<int>(type),
				message.data ? message.data : "(no message)");

			// We abort on error since continuing with a broken GPU state
			// is dangerous.
			std::abort();
		}
	);

	wgpu::Future future = adapter.RequestDevice(
		&deviceDesc,
		wgpu::CallbackMode::WaitAnyOnly,
		[&](wgpu::RequestDeviceStatus status, wgpu::Device result,
			wgpu::StringView message)
		{
			OP_CHECK(status == wgpu::RequestDeviceStatus::Success);

			device_ = std::move(result);
		});

	instance_.await(future);

	OP_CHECK(device_ && "Failed to acquire Wgpu device");

	// Get the queue, there's only one queue in WebGPU (unlike Vulkan).
	queue_ = device_.GetQueue();

	OP_LOG_INFO("acquired Wgpu device");
}

} // namespace graphics