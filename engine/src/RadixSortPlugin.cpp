#include "engine/RadixSortPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "graphics/Device.hpp"
#include "graphics/ValueBuffer.hpp"

namespace engine
{

namespace // anonymous
{

// Tunable.
constexpr std::uint32_t BITS_PER_PASS = 4u;
constexpr std::uint32_t WORKGROUP_SIZE_X = 256u;
constexpr std::uint32_t KEYS_PER_INVOCATION = 8u;

// Derived (calculated).
constexpr std::uint32_t BUCKETS_PER_HISTOGRAM = 1u << BITS_PER_PASS;
constexpr std::uint32_t KEYS_PER_WORKGROUP =
	WORKGROUP_SIZE_X * KEYS_PER_INVOCATION;

// TODO: in math module utils::ceil_div?
constexpr std::uint32_t ceil_div(std::uint32_t a, std::uint32_t b)
{
	return (a + b - 1u) / b;
}

constexpr std::uint32_t key_workgroup_count(std::uint32_t keyCount)
{
	return ceil_div(keyCount, KEYS_PER_WORKGROUP);
}

constexpr std::uint32_t histograms_length(std::uint32_t keyCount)
{
	return key_workgroup_count(keyCount) * BUCKETS_PER_HISTOGRAM;
}

const graphics::BindGroupLayoutDescriptor RADIX_SORT_PING_PONG_LAYOUT = {
	.label = "radix_sort_ping_pong",
	.entries =
		{
			graphics::layout_entry::uniform(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(4, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(5, wgpu::ShaderStage::Compute),
		},
};

void load_shader_sources(entt::registry& registry)
{
	shader_source::load(
		registry, "engine://shaders/sort/radix/build_histograms.wgsl");
	shader_source::load(
		registry, "engine://shaders/sort/radix/scatter_pairs.wgsl");
}

graphics::ComputePipelineKeyDescriptor specialize_build_histograms_pipeline(
	std::uint32_t passIndex)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix/build_histograms.wgsl",
	};

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_sort_build_histograms",
		.layout = {RADIX_SORT_PING_PONG_LAYOUT},
		.shader = shader,
		.entryPoint = "buildHistograms",
		.constants =
			{
				wgpu::ConstantEntry{
					.key = "WORKGROUP_SIZE_X",
					.value = WORKGROUP_SIZE_X,
				},
				wgpu::ConstantEntry{
					.key = "BITS_PER_PASS",
					.value = BITS_PER_PASS,
				},
				wgpu::ConstantEntry{
					.key = "KEYS_PER_INVOCATION",
					.value = KEYS_PER_INVOCATION,
				},
				wgpu::ConstantEntry{
					.key = "PASS_INDEX",
					.value = static_cast<double>(passIndex),
				},
			},
	};
}

graphics::ComputePipelineKeyDescriptor specialize_scatter_pairs_pipeline(
	std::uint32_t passIndex)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix/scatter_pairs.wgsl",
	};

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_sort_scatter_pairs",
		.layout = {RADIX_SORT_PING_PONG_LAYOUT},
		.shader = shader,
		.entryPoint = "scatterPairs",
		.constants =
			{
				wgpu::ConstantEntry{
					.key = "WORKGROUP_SIZE_X",
					.value = WORKGROUP_SIZE_X,
				},
				wgpu::ConstantEntry{
					.key = "BITS_PER_PASS",
					.value = BITS_PER_PASS,
				},
				wgpu::ConstantEntry{
					.key = "KEYS_PER_INVOCATION",
					.value = KEYS_PER_INVOCATION,
				},
				wgpu::ConstantEntry{
					.key = "PASS_INDEX",
					.value = static_cast<double>(passIndex),
				},
			},
	};
}

} // anonymous namespace

namespace radix
{

bool prepare(graphics::Device& device, graphics::PipelineCache& pipelineCache,
	RadixSortResources& resources, std::uint32_t capacity)
{
	bool reallocated = false;
	reallocated |= resources.keys.reserve(device, capacity);
	reallocated |= resources.values.reserve(device, capacity);
	reallocated |= resources.scratchKeys.reserve(device, capacity);
	reallocated |= resources.scratchValues.reserve(device, capacity);
	if (!reallocated)
	{
		return false;
	}

	// NOTE: graphics::UninitBuffer grows by at least 1.5x.
	const std::uint32_t keyCapacity = resources.keys.capacity();
	scan::prepare(device, pipelineCache, resources.histograms,
		histograms_length(keyCapacity));

	// Default key count to capacity.
	// Caller can later override it using radix::write_key_count or
	// radix::copy_key_count functions.
	resources.parameters.set(RadixSortParametersGpu{.keyCount = keyCapacity});
	resources.parameters.flush(device); // creates the buffer

	// Ping-pong bind groups for passes.
	auto buildBindGroup = [&](graphics::BindGroup& bindGroup,
							  const graphics::Resource<wgpu::Buffer>& srcKeys,
							  const graphics::Resource<wgpu::Buffer>& srcValues,
							  const graphics::Resource<wgpu::Buffer>& dstKeys,
							  const graphics::Resource<wgpu::Buffer>& dstValues)
	{
		bindGroup.build(device, pipelineCache, RADIX_SORT_PING_PONG_LAYOUT,
			{
				{0, resources.parameters.buffer()},
				{1, srcKeys},
				{2, srcValues},
				{3, dstKeys},
				{4, dstValues},
				{5, resources.histograms.items.buffer()},
			});
	};

	const graphics::Resource<wgpu::Buffer>& keys = resources.keys.buffer();
	const graphics::Resource<wgpu::Buffer>& values = resources.values.buffer();
	const graphics::Resource<wgpu::Buffer>& scratchKeys =
		resources.scratchKeys.buffer();
	const graphics::Resource<wgpu::Buffer>& scratchValues =
		resources.scratchValues.buffer();

	buildBindGroup(resources.pingPongBindGroups[0], keys, values, scratchKeys,
		scratchValues);
	buildBindGroup(resources.pingPongBindGroups[1], scratchKeys, scratchValues,
		keys, values);

	return true;
}

void write_key_count(const graphics::Device& device,
	RadixSortResources& resources, std::uint32_t keyCount)
{
	OP_CHECK(keyCount <= resources.keys.capacity() &&
		"Key count is larger than the capacity");

	resources.parameters.set(RadixSortParametersGpu{.keyCount = keyCount});
	resources.parameters.flush(device);
}

void copy_key_count(graphics::CommandEncoder& encoder,
	const RadixSortResources& resources, const wgpu::Buffer& source,
	std::uint64_t sourceOffset)
{
	encoder.copyBuffer(source, sourceOffset, resources.parameters.buffer(),
		offsetof(RadixSortParametersGpu, keyCount), sizeof(std::uint32_t));
}

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache, const RadixSortResources& resources,
	std::uint32_t keyBits)
{
	const std::uint32_t keyWorkgroupCount =
		key_workgroup_count(resources.keys.capacity());

	graphics::ComputePass pass = encoder.beginComputePass({});

	std::uint32_t passCount = (keyBits + BITS_PER_PASS - 1u) / BITS_PER_PASS;
	// NOTE: pass count needs to be even in order that final output values
	// end up in values and not scratchValues.
	// TODO: we could also allow caller to specify to read
	// from even or odd buffer
	OP_CHECK(passCount % 2 == 0 && "Pass count must be a multiple of 2");

	for (std::uint32_t passIndex = 0; passIndex < passCount; ++passIndex)
	{
		// Build histograms.
		pass.encoder.SetPipeline(*pipelineCache.load(
			specialize_build_histograms_pipeline(passIndex)));
		pass.encoder.SetBindGroup(
			0, resources.pingPongBindGroups[passIndex % 2]);

		pass.encoder.DispatchWorkgroups(keyWorkgroupCount);

		// Hillis Steele exclusive prefix sum of histograms.
		scan::exclusive_prefix_sum(pass, pipelineCache, resources.histograms);

		// Scatter keys and values (pairs).
		pass.encoder.SetPipeline(
			*pipelineCache.load(specialize_scatter_pairs_pipeline(passIndex)));
		pass.encoder.SetBindGroup(
			0, resources.pingPongBindGroups[passIndex % 2]);

		pass.encoder.DispatchWorkgroups(keyWorkgroupCount);
	}

	pass.encoder.End();
}

} // namespace radix

void RadixSortPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RadixSortPlugin, RenderPlugin);
	OP_REQUIRE_PLUGIN(RadixSortPlugin, ScanPlugin);
}

void RadixSortPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, Startup, load_shader_sources);
}

} // namespace engine
