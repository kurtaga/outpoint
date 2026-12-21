#include "engine/ScanPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "graphics/Device.hpp"

namespace engine
{

namespace // anonymous
{

// Tunable.
constexpr std::uint32_t WORKGROUP_SIZE_X = 256u;
constexpr std::uint32_t ITEMS_PER_INVOCATION = 16u;

// Derived (calculated).
constexpr std::uint32_t ITEMS_PER_WORKGROUP =
	WORKGROUP_SIZE_X * ITEMS_PER_INVOCATION;

// TODO: in math module utils::ceil_div?
constexpr std::uint32_t ceil_div(std::uint32_t a, std::uint32_t b)
{
	return (a + b - 1u) / b;
}

constexpr std::uint32_t workgroup_count(std::uint32_t count)
{
	return ceil_div(count, ITEMS_PER_WORKGROUP);
}

const graphics::BindGroupLayoutDescriptor SCAN_LEVEL_LAYOUT = {
	.label = "scan_level",
	.entries =
		{
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
		},
};

void load_shader_sources(entt::registry& registry)
{
	shader_source::load(
		registry, "engine://shaders/scan/exclusive_prefix_sum.wgsl");
}

graphics::ComputePipelineKeyDescriptor
specialize_exclusive_prefix_sum_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/scan/exclusive_prefix_sum.wgsl",
	};

	return graphics::ComputePipelineKeyDescriptor{
		.label = "scan_exclusive_prefix_sum",
		.layout = {SCAN_LEVEL_LAYOUT},
		.shader = shader,
		.entryPoint = "exclusivePrefixSum",
		.constants =
			{
				wgpu::ConstantEntry{
					.key = "WORKGROUP_SIZE_X",
					.value = WORKGROUP_SIZE_X,
				},
				wgpu::ConstantEntry{
					.key = "ITEMS_PER_INVOCATION",
					.value = ITEMS_PER_INVOCATION,
				},
			},
	};
}

graphics::ComputePipelineKeyDescriptor
specialize_add_workgroup_offsets_pipeline()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/scan/exclusive_prefix_sum.wgsl",
	};

	return graphics::ComputePipelineKeyDescriptor{
		.label = "scan_add_workgroup_offsets",
		.layout = {SCAN_LEVEL_LAYOUT},
		.shader = shader,
		.entryPoint = "addWorkgroupOffsets",
		.constants =
			{
				wgpu::ConstantEntry{
					.key = "WORKGROUP_SIZE_X",
					.value = WORKGROUP_SIZE_X,
				},
				wgpu::ConstantEntry{
					.key = "ITEMS_PER_INVOCATION",
					.value = ITEMS_PER_INVOCATION,
				},
			},
	};
}

} // anonymous namespace

namespace scan
{

bool prepare(graphics::Device& device, graphics::PipelineCache& pipelineCache,
	ScanResources& resources, std::uint32_t capacity)
{
	bool reallocated = false;
	reallocated |= resources.items.reserve(device, capacity);
	reallocated |= resources.workgroupAggregates.reserve(
		device, workgroup_count(resources.items.capacity()));
	reallocated |= resources.aggregate.reserve(device, 1);

	if (!reallocated)
	{
		return false;
	}

	auto buildBindGroup =
		[&](graphics::BindGroup& bindGroup,
			const graphics::Resource<wgpu::Buffer>& items,
			const graphics::Resource<wgpu::Buffer>& workgroupAggregates)
	{
		bindGroup.build(device, pipelineCache, SCAN_LEVEL_LAYOUT,
			{
				{0, items},
				{1, workgroupAggregates},
			});
	};

	const graphics::Resource<wgpu::Buffer>& items = resources.items.buffer();
	const graphics::Resource<wgpu::Buffer>& workgroupAggregates =
		resources.workgroupAggregates.buffer();
	const graphics::Resource<wgpu::Buffer>& aggregate =
		resources.aggregate.buffer();

	buildBindGroup(resources.levelBindGroups[0], items, workgroupAggregates);
	buildBindGroup(
		resources.levelBindGroups[1], workgroupAggregates, aggregate);

	return true;
}

void exclusive_prefix_sum(graphics::ComputePass& pass,
	graphics::PipelineCache& pipelineCache, const ScanResources& resources)
{
	const std::uint32_t workgroupCount =
		workgroup_count(resources.items.capacity());

	// The second level scans workgroupAggregates with a single workgroup,
	// which covers at most ITEMS_PER_WORKGROUP of them.
	// Aggregates past that would stay unscanned and their workgroups
	// would silently get wrong offsets.
	OP_CHECK(workgroupCount <= ITEMS_PER_WORKGROUP &&
		"Too many first level workgroups for a single second level workgroup");

	pass.encoder.SetPipeline(
		*pipelineCache.load(specialize_exclusive_prefix_sum_pipeline()));
	pass.encoder.SetBindGroup(0, resources.levelBindGroups[0]);

	pass.encoder.DispatchWorkgroups(workgroupCount);

	if (workgroupCount == 1u)
	{
		// No need for 2-level scan.
		return;
	}

	pass.encoder.SetBindGroup(0, resources.levelBindGroups[1]);

	pass.encoder.DispatchWorkgroups(1);

	pass.encoder.SetPipeline(
		*pipelineCache.load(specialize_add_workgroup_offsets_pipeline()));
	pass.encoder.SetBindGroup(0, resources.levelBindGroups[0]);

	pass.encoder.DispatchWorkgroups(workgroupCount);
}

} // namespace scan

void ScanPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ScanPlugin, RenderPlugin);
}

void ScanPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, Startup, load_shader_sources);
}

} // namespace engine
