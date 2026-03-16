#include "renderer/Device.hpp"

#include <iostream>

#include "renderer/WgpuInstance.hpp"
#include "renderer/WgpuAsync.hpp"
#include "renderer/Surface.hpp"

namespace renderer
{

Device::Device(WgpuInstance& instance, const DeviceDesc& desc)
{
	// Headless mode.
	requestAdapter(instance, nullptr);
	requestDevice(instance, desc);
	queryAndStoreLimits();
}

Device::Device(WgpuInstance& instance, const Surface& compatibleSurface,
	const DeviceDesc& desc)
{
	// Windowed mode.
	// Adapter must be compatible with the surface for presenting.
	requestAdapter(instance, &compatibleSurface);
	requestDevice(instance, desc);
	queryAndStoreLimits();
}


Buffer Device::createBuffer(const BufferDesc& desc)
{
	if (desc.size == 0)
	{
		throw std::runtime_error("Buffer size must be > 0");
	}

	wgpu::BufferDescriptor wgpuDesc{};
	wgpuDesc.size = desc.size;
	wgpuDesc.usage = to_wgpu(desc.usage);
	wgpuDesc.label = desc.label;
	// mappedAtCreation:
	// - false means buffer is created in GPU-only memory,
	// - true, buffer starts CPU-mapped for initial data upload.
	wgpuDesc.mappedAtCreation = desc.mappedAtCreation;

	wgpu::Buffer handle = device_.CreateBuffer(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create buffer: ") += desc.label);
	}

	return Buffer(std::move(handle), desc);
}

void Device::writeBuffer(Buffer& dst, uint64_t offset,
	std::span<const std::byte> data)
{
	// queue_.WriteBuffer() handles staging internally:
	// 1. allocates internal staging buffer,
	// 2. copies data to staging,
	// 3. enqueues GPU copy from staging to dst.
	// Convenient but not optimal for large/frequent uploads.
	queue_.WriteBuffer(dst.handle(), offset, data.data(), data.size_bytes());
}

void Device::writeBuffer(BufferSpan dst, std::span<const std::byte> data)
{
	assert(data.size_bytes() <= dst.sizeBytes);

	// queue_.WriteBuffer() handles staging internally:
	// 1. allocates internal staging buffer,
	// 2. copies data to staging,
	// 3. enqueues GPU copy from staging to dst.
	// Convenient but not optimal for large/frequent uploads.
	queue_.WriteBuffer(dst.buffer->handle(), dst.offsetBytes, data.data(),
		data.size_bytes());
}

void Device::copyBuffer(const Buffer& src, uint64_t srcOffset,
	Buffer& dst, uint64_t dstOffset, uint64_t size)
{
	// src needs CopySrc usage, dst needs CopyDst usage.
	auto encoder = createCommandEncoder("copyBuffer");
	encoder.CopyBufferToBuffer(src.handle(), srcOffset, dst.handle(), dstOffset, size);

	wgpu::CommandBuffer commands = encoder.Finish();
	submit({ &commands, 1 });
}

std::vector<uint8_t> Device::readBuffer(Buffer& src, uint64_t offset, uint64_t size)
{
	// NOTE: Blocking operation, stalls CPU until GPU work completes.
	// Only use for debugging or infrequent readback.
	Buffer* bufferToMap = &src;
	Buffer staging;

	// GPU buffers aren't CPU-readable, need staging buffer.
	if (!src.canMapRead())
	{
		staging = createBuffer({
			.size = size,
			.usage = BufferUsage::Readback,
			.label = "readBuffer_staging"
		});
		copyBuffer(src, offset, staging, 0, size);
		bufferToMap = &staging;
		offset = 0;
	}

	// Use wgpu_await to block until mapping completes.
	async::wgpu_await<wgpu::MapAsyncStatus>(
		device_,
		[&](auto callback, void* userdata)
		{
			bufferToMap->handle().MapAsync(wgpu::MapMode::Read, offset, size,
				wgpu::CallbackMode::AllowSpontaneous, callback, userdata);
		}
	);

	// Copy mapped data out.
	const void* mapped = bufferToMap->handle().GetConstMappedRange(offset, size);
	if (!mapped)
	{
		bufferToMap->handle().Unmap();
		throw std::runtime_error("GetConstMappedRange returned null");
	}

	std::vector<uint8_t> result(size);

	std::memcpy(result.data(), mapped, size);

	bufferToMap->handle().Unmap();

	return result;
}

Texture Device::createTexture(const TextureDesc& desc)
{
	if (desc.width == 0 || desc.height == 0)
	{
		throw std::runtime_error("Texture dimensions must be > 0");
	}

	wgpu::TextureDescriptor wgpuDesc{};
	wgpuDesc.size.width = desc.width;
	wgpuDesc.size.height = desc.height;
	wgpuDesc.size.depthOrArrayLayers = desc.depthOrArrayLayers;
	wgpuDesc.format = desc.format;
	wgpuDesc.usage = to_wgpu(desc.usage);
	wgpuDesc.dimension = desc.dimension;
	wgpuDesc.mipLevelCount = desc.mipLevelCount;
	wgpuDesc.sampleCount = desc.sampleCount;
	wgpuDesc.label = desc.label;

	wgpu::Texture handle = device_.CreateTexture(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create texture: ") += desc.label);
	}

	return Texture(std::move(handle), desc);
}

void Device::writeTexture(Texture& dst, std::span<const std::byte> data,
	uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t mipLevel)
{
	// Destination: which texture and where.
	wgpu::TexelCopyTextureInfo dstInfo{};
	dstInfo.texture = dst.handle();
	dstInfo.mipLevel = mipLevel;
	dstInfo.origin = { x, y, 0 };
	dstInfo.aspect = wgpu::TextureAspect::All;

	// Source data layout.
	uint32_t bpp = dst.bytesPerPixel();
	uint32_t bytesPerRow = width * bpp;

	wgpu::TexelCopyBufferLayout srcLayout{};
	srcLayout.offset = 0;
	srcLayout.bytesPerRow = bytesPerRow;
	srcLayout.rowsPerImage = height;

	// Copy extent.
	wgpu::Extent3D copySize{};
	copySize.width = width;
	copySize.height = height;
	copySize.depthOrArrayLayers = 1;

	queue_.WriteTexture(&dstInfo, data.data(), data.size_bytes(), &srcLayout, &copySize);
}

Sampler Device::createSampler(const SamplerDesc& desc)
{
	wgpu::SamplerDescriptor wgpuDesc{};
	wgpuDesc.addressModeU = desc.addressU;
	wgpuDesc.addressModeV = desc.addressV;
	wgpuDesc.addressModeW = desc.addressW;
	wgpuDesc.minFilter = desc.minFilter;
	wgpuDesc.magFilter = desc.magFilter;
	wgpuDesc.mipmapFilter = desc.mipmapFilter;
	wgpuDesc.lodMinClamp = desc.lodMinClamp;
	wgpuDesc.lodMaxClamp = desc.lodMaxClamp;
	wgpuDesc.compare = desc.compare;
	wgpuDesc.maxAnisotropy = desc.maxAnisotropy;
	wgpuDesc.label = desc.label;

	wgpu::Sampler handle = device_.CreateSampler(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create sampler: ") += desc.label);
	}

	return Sampler(std::move(handle), desc);
}

BindGroupLayout Device::createBindGroupLayout(const BindGroupLayoutDesc& desc)
{
	wgpu::BindGroupLayoutDescriptor wgpuDesc{};
	wgpuDesc.entryCount = desc.entries.size();
	wgpuDesc.entries = desc.entries.data();
	wgpuDesc.label = desc.label;

	wgpu::BindGroupLayout handle = device_.CreateBindGroupLayout(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create bind group layout: ") += desc.label);
	}

	return BindGroupLayout(std::move(handle), std::string(desc.label));
}

BindGroup Device::createBindGroup(const BindGroupLayout& layout, const BindGroupDesc& desc)
{
	wgpu::BindGroupDescriptor wgpuDesc{};
	wgpuDesc.layout = layout.handle();
	wgpuDesc.entryCount = desc.entries.size();
	wgpuDesc.entries = desc.entries.data();
	wgpuDesc.label = desc.label;

	wgpu::BindGroup handle = device_.CreateBindGroup(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create bind group: ") += desc.label);
	}

	return BindGroup(std::move(handle), std::string(desc.label));
}

ShaderModule Device::createShaderModule(const ShaderModuleDesc& desc)
{
	wgpu::ShaderSourceWGSL wgslDesc{};
	wgslDesc.code = desc.source;

	wgpu::ShaderModuleDescriptor moduleDesc{};
	moduleDesc.nextInChain = &wgslDesc;
	moduleDesc.label = desc.label;

	wgpu::ShaderModule handle = device_.CreateShaderModule(&moduleDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create shader module: ") += desc.label);
	}

	return ShaderModule(std::move(handle), std::string(desc.label));
}

PipelineLayout Device::createPipelineLayout(const PipelineLayoutDesc& desc)
{
	wgpu::PipelineLayoutDescriptor wgpuDesc{};
	wgpuDesc.bindGroupLayoutCount = desc.bindGroupLayouts.size();
	wgpuDesc.bindGroupLayouts = desc.bindGroupLayouts.data();
	wgpuDesc.label = desc.label;

	wgpu::PipelineLayout handle = device_.CreatePipelineLayout(&wgpuDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create pipeline layout: ") += desc.label);
	}

	return PipelineLayout(std::move(handle), std::string(desc.label));
}

RenderPipeline Device::createRenderPipeline(const RenderPipelineDesc& desc,
	const PipelineLayout* layout)
{
	if (!desc.vertex.module)
	{
		throw std::runtime_error("RenderPipeline requires a vertex shader module");
	}

	// Vertex buffer layouts describe how vertex data is organized in memory.
	// We need to keep attribute vectors alive until CreateRenderPipeline() returns.
	std::vector<std::vector<wgpu::VertexAttribute>> attributeStorage;
	std::vector<wgpu::VertexBufferLayout> vertexBuffers;

	for (const auto& buffer : desc.vertex.buffers)
	{
		// Each buffer slot can have multiple attributes (e.g., position + normal interleaved).
		auto& attrs = attributeStorage.emplace_back();
		for (const auto& attr : buffer.attributes)
		{
			attrs.push_back({
				.format = attr.format,
				.offset = attr.offset,
				.shaderLocation = attr.shaderLocation,  // Maps to @location(N) in shader.
			});
		}

		vertexBuffers.push_back({
			.stepMode = buffer.stepMode,  // Vertex (per-vertex) or Instance (per-instance).
			.arrayStride = buffer.stride,
			.attributeCount = attrs.size(),
			.attributes = attrs.data(),
		});
	}

	wgpu::VertexState vertexState{};
	vertexState.module = desc.vertex.module->handle();
	vertexState.entryPoint = desc.vertex.entryPoint;
	vertexState.bufferCount = vertexBuffers.size();
	vertexState.buffers = vertexBuffers.data();

	// Primitive state controls how vertices are assembled into primitives.
	wgpu::PrimitiveState primitiveState{};
	primitiveState.topology = desc.topology;
	primitiveState.cullMode = desc.cullMode;
	primitiveState.frontFace = desc.frontFace;  // CCW = counter-clockwise winding is front-facing.

	// Multisample state for MSAA. count=1 means no multisampling.
	wgpu::MultisampleState multisampleState{};
	multisampleState.count = desc.sampleCount;
	multisampleState.mask = ~0u;  // All samples enabled.
	multisampleState.alphaToCoverageEnabled = false;

	// Fragment state is optional - omit for depth-only passes (e.g., shadow maps).
	// We need to keep blend states alive until CreateRenderPipeline() returns.
	std::vector<wgpu::ColorTargetState> colorTargets;
	std::vector<wgpu::BlendState> blendStates;
	wgpu::FragmentState fragmentState{};
	bool hasFragment = desc.fragment.has_value() && desc.fragment->module;

	if (hasFragment)
	{
		const auto& frag = *desc.fragment;

		// Each color target corresponds to a render attachment (framebuffer output).
		for (const auto& target : frag.targets)
		{
			wgpu::ColorTargetState colorTarget{};
			colorTarget.format = target.format;
			colorTarget.writeMask = target.writeMask;

			if (target.blend.has_value())
			{
				// Blending defines how fragment output combines with existing framebuffer values.
				auto& bs = blendStates.emplace_back();
				bs.color.operation = target.blend->color.operation;
				bs.color.srcFactor = target.blend->color.srcFactor;
				bs.color.dstFactor = target.blend->color.dstFactor;
				bs.alpha.operation = target.blend->alpha.operation;
				bs.alpha.srcFactor = target.blend->alpha.srcFactor;
				bs.alpha.dstFactor = target.blend->alpha.dstFactor;
				colorTarget.blend = &bs;
			}

			colorTargets.push_back(colorTarget);
		}

		fragmentState.module = frag.module->handle();
		fragmentState.entryPoint = frag.entryPoint;
		fragmentState.targetCount = colorTargets.size();
		fragmentState.targets = colorTargets.data();
	}

	// Depth/stencil state is optional - omit for 2D/UI rendering without depth testing.
	wgpu::DepthStencilState depthStencilState{};
	bool hasDepthStencil = desc.depthStencil.has_value();

	if (hasDepthStencil)
	{
		const auto& ds = *desc.depthStencil;
		depthStencilState.format = ds.format;
		depthStencilState.depthWriteEnabled = ds.depthWriteEnabled;
		depthStencilState.depthCompare = ds.depthCompare;  // Less = closer fragments win.
	}

	// Assemble final descriptor. nullptr layout = auto layout from shader reflection.
	wgpu::RenderPipelineDescriptor pipelineDesc{};
	pipelineDesc.label = desc.label;
	pipelineDesc.layout = layout ? layout->handle() : nullptr;
	pipelineDesc.vertex = vertexState;
	pipelineDesc.primitive = primitiveState;
	pipelineDesc.multisample = multisampleState;
	pipelineDesc.fragment = hasFragment ? &fragmentState : nullptr;
	pipelineDesc.depthStencil = hasDepthStencil ? &depthStencilState : nullptr;

	wgpu::RenderPipeline handle = device_.CreateRenderPipeline(&pipelineDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create render pipeline: ") += desc.label);
	}

	return RenderPipeline(std::move(handle), std::string(desc.label));
}

ComputePipeline Device::createComputePipeline(const ComputePipelineDesc& desc,
	const PipelineLayout* layout)
{
	if (!desc.module)
	{
		throw std::runtime_error("ComputePipeline requires a shader module");
	}

	// Compute pipelines are simpler than render pipelines - just shader + layout.
	wgpu::ComputePipelineDescriptor pipelineDesc{};
	pipelineDesc.label = desc.label;
	pipelineDesc.layout = layout ? layout->handle() : nullptr;
	pipelineDesc.compute.module = desc.module->handle();
	pipelineDesc.compute.entryPoint = desc.entryPoint;

	wgpu::ComputePipeline handle = device_.CreateComputePipeline(&pipelineDesc);
	if (!handle)
	{
		throw std::runtime_error(
			std::string("Failed to create compute pipeline: ") += desc.label);
	}

	return ComputePipeline(std::move(handle), std::string(desc.label));
}

wgpu::CommandEncoder Device::createCommandEncoder(const char* label)
{
	wgpu::CommandEncoderDescriptor desc{};
	desc.label = label;

	return device_.CreateCommandEncoder(&desc);
}

void Device::submit(std::span<const wgpu::CommandBuffer> commands)
{
	queue_.Submit(commands.size(), commands.data());
}

void Device::requestAdapter(WgpuInstance& instance, const Surface* compatibleSurface)
{
	// The adapter represents a physical GPU and its capabilities.
	// If a surface is provided, the adapter must support presenting to it.
	wgpu::RequestAdapterOptions options{};
	options.powerPreference = wgpu::PowerPreference::HighPerformance;
	options.compatibleSurface = compatibleSurface ? compatibleSurface->handle() : nullptr;

	// TODO: understand better.
	// wgpu_await<Result, Status> blocks until the async operation completes.
	// It calls instance.ProcessEvents() in a loop until the callback fires.
	adapter_ = async::wgpu_await<wgpu::Adapter, wgpu::RequestAdapterStatus>(
		instance.handle(),
		[&](auto callback, void* userdata)
		{
#ifdef __EMSCRIPTEN__
			instance.handle().RequestAdapter(&options, wgpu::CallbackMode::AllowSpontaneous,
				callback, userdata);
#else
			instance.handle().RequestAdapter(&options, wgpu::CallbackMode::AllowProcessEvents,
				callback, userdata);
#endif
		}
	);

	if (!adapter_)
	{
		throw std::runtime_error("Failed to get WebGPU adapter");
	}

	std::cout << "Acquired WebGPU adapter" << std::endl;
}

void Device::requestDevice(WgpuInstance& instance, const DeviceDesc& desc)
{
	// The device is the logical connection to the GPU.
	// We request specific limits/features here. Currently we request the max
	// limits the adapter supports, but you could request only what you need.

	// Query what the adapter supports.
	wgpu::AdapterInfo adapterInfo{};
	adapter_.GetInfo(&adapterInfo);
	std::cout << "Got adapter" << std::endl;

	wgpu::Limits adapterLimits{};
	adapter_.GetLimits(&adapterLimits);

	// TODO: use desc.requiredLimits to request only what's needed.
	// Currently max out everything the adapter allows.
	wgpu::Limits requestedLimits = adapterLimits;

	wgpu::DeviceDescriptor deviceDesc{};
	deviceDesc.requiredLimits = &requestedLimits;

	// Set up error callback.
	deviceDesc.SetUncapturedErrorCallback(
		[](const wgpu::Device& /*device*/, wgpu::ErrorType type, wgpu::StringView message)
		{
			std::cerr << "WebGPU Error [" << static_cast<int>(type) << "]: "
				<< (message.data ? message.data : "(no message)")
				<< std::endl;

			// We abort on error since continuing with a broken GPU state is dangerous.
			std::abort();
		}
	);

	// Request device asynchronously, block until done.
	device_ = async::wgpu_await<wgpu::Device, wgpu::RequestDeviceStatus>(
		instance.handle(),
		[&](auto callback, void* userdata)
		{
			adapter_.RequestDevice(
				&deviceDesc,
#ifdef __EMSCRIPTEN__
				wgpu::CallbackMode::AllowSpontaneous,
#else
				wgpu::CallbackMode::AllowProcessEvents,
#endif
				callback,
				userdata
			);
		}
	);

	if (!device_)
	{
		throw std::runtime_error("Failed to get WebGPU device");
	}

	// Get the queue, there's only one queue in WebGPU (unlike Vulkan).
	queue_ = device_.GetQueue();

	std::cout << "Acquired WebGPU device" << std::endl;
}

void Device::queryAndStoreLimits()
{
	// Query the actual limits of the device we got.
	// These may differ from what we requested (we get at least what we asked for).
	wgpu::Limits deviceLimits{};
	device_.GetLimits(&deviceLimits);

	limits_.minUniformOffsetAlignmentBytes = deviceLimits.minUniformBufferOffsetAlignment;
	limits_.minStorageOffsetAlignmentBytes = deviceLimits.minStorageBufferOffsetAlignment;
	limits_.maxBufferSizeBytes = deviceLimits.maxBufferSize;

	std::cout << "Device limits:"
		<< "\n  minUniformOffsetAlignment: " << limits_.minUniformOffsetAlignmentBytes
		<< "\n  minStorageOffsetAlignment: " << limits_.minStorageOffsetAlignmentBytes
		<< "\n  maxBufferSize: " << limits_.maxBufferSizeBytes
		<< std::endl;
}

} // namespace renderer
