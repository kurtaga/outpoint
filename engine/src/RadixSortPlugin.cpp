#include "engine/RadixSortPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "graphics/Device.hpp"

namespace engine
{

namespace // anonymous
{

void load_shader_sources(entt::registry& registry)
{
	shader_source::load(registry, "engine://shaders/sort/radix_dev/map.wgsl");
}

graphics::ComputePipelineKeyDescriptor specialize_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix_dev/map.wgsl" };

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_map",
		.layout = { RadixBindGroup::LAYOUT },
		.shader = shader,
		.entryPoint = "map",
	};
}

} // anonymous namespace

namespace radix
{

RadixResources prepare(const graphics::Device& device,
	graphics::PipelineCache& pipelineCache, const wgpu::Buffer& keys,
	std::uint64_t count)
{
	const wgpu::Buffer values =
		device.createBuffer(wgpu::BufferDescriptor{
		.usage = wgpu::BufferUsage::Storage |
			wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
		.size = count * sizeof(std::uint32_t),
	});

	const wgpu::Buffer scratchKeys =
		device.createBuffer(wgpu::BufferDescriptor{
			.usage = wgpu::BufferUsage::Storage |
				wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
			.size = count * sizeof(std::uint32_t),
	});

	const wgpu::Buffer scratchValues =
		device.createBuffer(wgpu::BufferDescriptor{
		.usage = wgpu::BufferUsage::Storage |
			wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
		.size = count * sizeof(std::uint32_t),
	});

	wgpu::BindGroup bindGroup = device.createBindGroup(
		graphics::BindGroupDescriptor{
			.label = type::label<RadixBindGroup>(),
			.layout = *pipelineCache.load(
				RadixBindGroup::LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0,
					.buffer = keys,
					.offset = 0,
					.size = count * sizeof(std::uint32_t),
				},
				wgpu::BindGroupEntry{
					.binding = 1,
					.buffer = values,
					.offset = 0,
					.size = count * sizeof(std::uint32_t),
				},
				wgpu::BindGroupEntry{
					.binding = 2,
					.buffer = scratchKeys,
					.offset = 0,
					.size = count * sizeof(std::uint32_t),
				},
				wgpu::BindGroupEntry{
					.binding = 3,
					.buffer = scratchValues,
					.offset = 0,
					.size = count * sizeof(std::uint32_t),
				},
			},
		});

	return RadixResources{
		.keys = keys,
		.values = values,
		.scratchKeys = scratchKeys,
		.scratchValues = scratchValues,
		.bindGroup = RadixBindGroup{ .bindGroup = bindGroup },
		.count = count
	};
}

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache, const RadixResources& resources)
{
	graphics::ComputePass pass = encoder.beginComputePass({});

	pass.encoder.SetPipeline(*pipelineCache.load(specialize_pipeline()));
	pass.encoder.SetBindGroup(0, resources.bindGroup.bindGroup);

	pass.encoder.DispatchWorkgroups(1);

	pass.encoder.End();
}

} // namespace radix

void RadixSortPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RadixSortPlugin, RenderPlugin);
}

void RadixSortPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, Startup, load_shader_sources);
}

} // namespace engine