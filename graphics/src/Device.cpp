#include "graphics/Device.hpp"

#include <cstring>
#include <iostream>
#include <utility>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "graphics/Surface.hpp"
#include "graphics/WgpuInstance.hpp"

namespace graphics
{

Device::Device(WgpuInstance& instance, const DeviceDescriptor& descriptor)
{
	requestDevice(instance, descriptor);
}

Resource<wgpu::Buffer> Device::createBuffer(
	const wgpu::BufferDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating buffer '{}'", std::string_view(descriptor.label));

	return Resource{device_.CreateBuffer(&descriptor)};
}

Resource<wgpu::Texture> Device::createTexture(
	const wgpu::TextureDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating texture '{}'", std::string_view(descriptor.label));

	return Resource{device_.CreateTexture(&descriptor)};
}

Resource<wgpu::Sampler> Device::createSampler(
	const wgpu::SamplerDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating sampler '{}'", std::string_view(descriptor.label));

	return Resource{device_.CreateSampler(&descriptor)};
}

wgpu::ShaderModule Device::createShaderModule(
	const ShaderModuleDescriptor& sourceDescriptor) const
{
	OP_LOG_TRACE("creating shader module '{}'", sourceDescriptor.label);

	const wgpu::ShaderSourceWGSL wgslSource{
		wgpu::ShaderSourceWGSL::Init{
			.code = std::string_view(sourceDescriptor.code),
		},
	};

	const wgpu::ShaderModuleDescriptor wgpuDescriptor{
		.nextInChain = &wgslSource,
		.label = sourceDescriptor.label,
	};

	return device_.CreateShaderModule(&wgpuDescriptor);
}

wgpu::BindGroupLayout Device::createBindGroupLayout(
	const BindGroupLayoutDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating bind group layout '{}'", descriptor.label);

	wgpu::BindGroupLayoutDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.entryCount = descriptor.entries.size(),
		.entries = descriptor.entries.data(),
	};

	return device_.CreateBindGroupLayout(&wgpuDescriptor);
}

wgpu::BindGroup Device::createBindGroup(
	const BindGroupDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating bind group '{}'", descriptor.label);

	wgpu::BindGroupDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.layout = descriptor.layout,
		.entryCount = descriptor.entries.size(),
		.entries = descriptor.entries.data(),
	};

	return device_.CreateBindGroup(&wgpuDescriptor);
}

wgpu::PipelineLayout Device::createPipelineLayout(
	const PipelineLayoutDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating pipeline layout '{}'", descriptor.label);

	wgpu::PipelineLayoutDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.bindGroupLayoutCount = descriptor.bindGroupLayouts.size(),
		.bindGroupLayouts = descriptor.bindGroupLayouts.data(),
	};

	return device_.CreatePipelineLayout(&wgpuDescriptor);
}

wgpu::RenderPipeline Device::createRenderPipeline(
	const RenderPipelineDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating render pipeline '{}'", descriptor.label);

	std::vector<wgpu::VertexBufferLayout> vertexBuffers;
	vertexBuffers.reserve(descriptor.vertex.buffers.size());
	for (const VertexBufferLayout& buffer : descriptor.vertex.buffers)
	{
		vertexBuffers.push_back(wgpu::VertexBufferLayout{
			.stepMode = buffer.stepMode,
			.arrayStride = buffer.arrayStride,
			.attributeCount = buffer.attributes.size(),
			.attributes = buffer.attributes.data(),
		});
	}

	std::vector<wgpu::ColorTargetState> colorTargets;
	wgpu::FragmentState fragment{};
	if (descriptor.fragment)
	{
		colorTargets.reserve(descriptor.fragment->colorTargets.size());
		for (const ColorTargetState& target : descriptor.fragment->colorTargets)
		{
			colorTargets.push_back(wgpu::ColorTargetState{
				.format = target.format,
				.blend = target.blend ? &target.blend.value() : nullptr,
				.writeMask = target.writeMask,
			});
		}

		fragment = wgpu::FragmentState{
			.module = descriptor.fragment->shader,
			.entryPoint = descriptor.fragment->entryPoint,
			.constantCount = descriptor.fragment->constants.size(),
			.constants = descriptor.fragment->constants.data(),
			.targetCount = colorTargets.size(),
			.targets = colorTargets.data(),
		};
	}

	const wgpu::RenderPipelineDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.layout = descriptor.layout,
		.vertex =
			{
				.module = descriptor.vertex.shader,
				.entryPoint = descriptor.vertex.entryPoint,
				.constantCount = descriptor.vertex.constants.size(),
				.constants = descriptor.vertex.constants.data(),
				.bufferCount = vertexBuffers.size(),
				.buffers = vertexBuffers.data(),
			},
		.primitive =
			{
				.topology = descriptor.topology,
				.frontFace = descriptor.frontFace,
				.cullMode = descriptor.cullMode,
			},
		.depthStencil = descriptor.depthStencilState
			? &descriptor.depthStencilState.value()
			: nullptr,
		.multisample =
			{
				.count = descriptor.sampleCount,
			},
		.fragment = descriptor.fragment ? &fragment : nullptr,
	};

	return device_.CreateRenderPipeline(&wgpuDescriptor);
}

wgpu::ComputePipeline Device::createComputePipeline(
	const ComputePipelineDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating compute pipeline '{}'", descriptor.label);

	const wgpu::ComputePipelineDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.layout = descriptor.layout,
		.compute =
			{
				.module = descriptor.shader,
				.entryPoint = descriptor.entryPoint,
				.constantCount = descriptor.constants.size(),
				.constants = descriptor.constants.data(),
			},
	};

	return device_.CreateComputePipeline(&wgpuDescriptor);
}

wgpu::QuerySet Device::createQuerySet(
	const wgpu::QuerySetDescriptor& descriptor) const
{
	OP_LOG_TRACE("creating query set '{}'", std::string_view(descriptor.label));

	return device_.CreateQuerySet(&descriptor);
}

CommandEncoder Device::createCommandEncoder(
	wgpu::CommandEncoderDescriptor descriptor,
	TracyWgpuProfiler* profiler) const
{
	return CommandEncoder{
		device_.CreateCommandEncoder(&descriptor),
		profiler,
	};
}

void Device::writeBuffer(wgpu::Buffer destination, std::uint64_t offsetBytes,
	std::span<const std::byte> data) const
{
	// queue_.WriteBuffer() handles staging internally:
	// 1. allocates internal staging buffer,
	// 2. copies data to staging,
	// 3. enqueues GPU copy from staging to destination.
	// Convenient but not optimal for large/frequent uploads.
	queue_.WriteBuffer(
		destination, offsetBytes, data.data(), data.size_bytes());

	// NOTE: wgpu::CommandEncoder also exposes writeBuffer.
	// I think encoder's method is meant when you need precise timing on
	// when the write happens.
}

void Device::submit(std::span<const wgpu::CommandBuffer> commands) const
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

bool Device::hasFeature(wgpu::FeatureName feature) const
{
	return device_.HasFeature(feature);
}

void Device::requestDevice(
	WgpuInstance& instance, const DeviceDescriptor& descriptor)
{
	wgpu::Adapter adapter = instance.requestAdapter(); // pick a Gpu

	// The device is the logical connection to the Gpu.
	// Currently, we request the max limits the adapter supports,
	// but you could request only what you need.
	wgpu::Limits adapterLimits{};
	adapter.GetLimits(&adapterLimits);

	std::vector<wgpu::FeatureName> features;
	for (const wgpu::FeatureName feature : descriptor.requiredFeatures)
	{
		OP_CHECK(adapter.HasFeature(feature) &&
			"GPU does not support a required feature");
		features.push_back(feature);
	}

	for (const wgpu::FeatureName feature : descriptor.optionalFeatures)
	{
		if (adapter.HasFeature(feature))
		{
			features.push_back(feature);
		}
	}

	wgpu::DeviceDescriptor wgpuDescriptor{
		wgpu::DeviceDescriptor::Init{
			.requiredFeatureCount = features.size(),
			.requiredFeatures = features.data(),
			.requiredLimits = &adapterLimits,
		},
	};

#ifndef __EMSCRIPTEN__
	wgpu::DawnTogglesDescriptor dawnToggles{};
	dawnToggles.enabledToggleCount = descriptor.enabledDawnToggles.size();
	dawnToggles.enabledToggles = descriptor.enabledDawnToggles.data();
	dawnToggles.disabledToggleCount = descriptor.disabledDawnToggles.size();
	dawnToggles.disabledToggles = descriptor.disabledDawnToggles.data();

	wgpuDescriptor.nextInChain = &dawnToggles;
#endif

	// Set up error callback.
	wgpuDescriptor.SetUncapturedErrorCallback(
		[](const wgpu::Device& device, wgpu::ErrorType type,
			wgpu::StringView message)
		{
			OP_LOG_ERROR("WebGPU error [{}]: {}", static_cast<int>(type),
				message.data ? message.data : "(no message)");

			// We abort on error since continuing with a broken GPU state
			// is dangerous.
			std::abort();
		});

	// Device loss is distinct from an uncaptured error.
	// Read more https://toji.dev/webgpu-best-practices/device-loss.html.
	wgpuDescriptor.SetDeviceLostCallback(wgpu::CallbackMode::AllowSpontaneous,
		[](const wgpu::Device& device, wgpu::DeviceLostReason reason,
			wgpu::StringView message)
		{
			if (reason == wgpu::DeviceLostReason::Destroyed ||
				reason == wgpu::DeviceLostReason::CallbackCancelled)
			{
				return;
			}

			OP_LOG_ERROR("WebGPU device lost [{}]: {}",
				static_cast<int>(reason),
				message.data ? message.data : "(no message)");
		});

	wgpu::Future future =
		adapter.RequestDevice(&wgpuDescriptor, wgpu::CallbackMode::WaitAnyOnly,
			[&](wgpu::RequestDeviceStatus status, wgpu::Device result,
				wgpu::StringView message)
			{
				OP_CHECK(status == wgpu::RequestDeviceStatus::Success);

				device_ = std::move(result);
			});

	instance.await(future);

	OP_CHECK(device_ && "Failed to acquire Wgpu device");

#if !defined(__EMSCRIPTEN__)
	// Dawn's own messages (e.g. performance warnings), otherwise dropped.
	device_.SetLoggingCallback(
		[](wgpu::LoggingType type, wgpu::StringView message)
		{
			const char* text = message.data ? message.data : "(no message)";
			switch (type)
			{
				case wgpu::LoggingType::Verbose:
					OP_LOG_TRACE("Dawn: {}", text);
					break;
				case wgpu::LoggingType::Info:
					OP_LOG_INFO("Dawn: {}", text);
					break;
				case wgpu::LoggingType::Warning:
					OP_LOG_WARN("Dawn: {}", text);
					break;
				case wgpu::LoggingType::Error:
					OP_LOG_ERROR("Dawn: {}", text);
					break;
			}
		});
#endif // !__EMSCRIPTEN__

	adapter_ = adapter;

	// Get the queue, there's only one queue in WebGPU (unlike Vulkan).
	queue_ = device_.GetQueue();

	OP_LOG_INFO("acquired Wgpu device");
}

} // namespace graphics
