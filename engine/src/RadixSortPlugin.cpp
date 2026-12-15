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

constexpr std::uint32_t BITS_PER_PASS = 6u;
constexpr std::uint32_t HISTOGRAM_BUCKETS = 1u << BITS_PER_PASS; // power of 2
constexpr std::uint32_t WORKGROUP_SIZE_X = 256u;
constexpr std::uint32_t KEYS_PER_INVOCATION = 1u;

constexpr std::uint32_t KEYS_PER_WORKGROUP =
	WORKGROUP_SIZE_X * KEYS_PER_INVOCATION;


void load_shader_sources(entt::registry& registry)
{
	shader_source::load(registry,
		"engine://shaders/sort/radix_dev/build_histograms.wgsl");
	shader_source::load(registry,
		"engine://shaders/sort/radix_dev/scan_histograms.wgsl");
	shader_source::load(registry,
		"engine://shaders/sort/radix_dev/scatter_pairs.wgsl");
}

graphics::ComputePipelineKeyDescriptor specialize_pipeline_build_histograms(
	std::uint32_t passIndex)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix_dev/build_histograms.wgsl" };

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_sort_build_histograms",
		.layout = { RadixBindGroup::LAYOUT },
		.shader = shader,
		.entryPoint = "buildHistograms",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = WORKGROUP_SIZE_X
			},
			wgpu::ConstantEntry{
				.key = "BITS_PER_PASS",
				.value = BITS_PER_PASS
			},
			wgpu::ConstantEntry{
				.key = "KEYS_PER_INVOCATION",
				.value = KEYS_PER_INVOCATION
			},
			wgpu::ConstantEntry{
				.key = "PASS_INDEX",
				.value = static_cast<double>(passIndex)
			},
		}
	};
}

graphics::ComputePipelineKeyDescriptor specialize_pipeline_scan_histograms()
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix_dev/scan_histograms.wgsl" };

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_sort_scan_histograms",
		.layout = { RadixBindGroup::LAYOUT },
		.shader = shader,
		.entryPoint = "scanHistograms",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = WORKGROUP_SIZE_X
			},
			wgpu::ConstantEntry{
				.key = "BITS_PER_PASS",
				.value = BITS_PER_PASS
			},
		}
	};
}

graphics::ComputePipelineKeyDescriptor specialize_pipeline_scatter_pairs(
	std::uint32_t passIndex)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/sort/radix_dev/scatter_pairs.wgsl" };

	return graphics::ComputePipelineKeyDescriptor{
		.label = "radix_sort_scatter_pairs",
		.layout = { RadixBindGroup::LAYOUT },
		.shader = shader,
		.entryPoint = "scatterPairs",
		.constants = {
			wgpu::ConstantEntry{
				.key = "WORKGROUP_SIZE_X",
				.value = WORKGROUP_SIZE_X
			},
			wgpu::ConstantEntry{
				.key = "BITS_PER_PASS",
				.value = BITS_PER_PASS
			},
			wgpu::ConstantEntry{
				.key = "KEYS_PER_INVOCATION",
				.value = KEYS_PER_INVOCATION
			},
			wgpu::ConstantEntry{
				.key = "PASS_INDEX",
				.value = static_cast<double>(passIndex)
			},
		}
	};
}

} // anonymous namespace

namespace radix
{

RadixResources prepare(const graphics::Device& device,
	graphics::PipelineCache& pipelineCache, const wgpu::Buffer& keys,
	std::uint32_t keyCount)
{
	std::uint32_t workgroupCount =
		(keyCount + KEYS_PER_WORKGROUP - 1u) / KEYS_PER_WORKGROUP;

	const wgpu::Buffer values =
		device.createBuffer(wgpu::BufferDescriptor{
		.usage = wgpu::BufferUsage::Storage |
			wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
		.size = keyCount * sizeof(std::uint32_t),
	});

	const wgpu::Buffer scratchKeys =
		device.createBuffer(wgpu::BufferDescriptor{
			.usage = wgpu::BufferUsage::Storage |
				wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
			.size = keyCount * sizeof(std::uint32_t),
		});

	const wgpu::Buffer scratchValues =
		device.createBuffer(wgpu::BufferDescriptor{
			.usage = wgpu::BufferUsage::Storage |
				wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc,
			.size = keyCount * sizeof(std::uint32_t),
		});

	const wgpu::Buffer histograms =
		device.createBuffer(wgpu::BufferDescriptor{
			.usage = wgpu::BufferUsage::Storage,
			.size = workgroupCount * HISTOGRAM_BUCKETS * sizeof(std::uint32_t)
		});

	graphics::ValueBuffer<RadixSortParametersGpu> parameters{
		graphics::ValueBufferDescriptor{
			.label = "radix_sort_parameters",
			.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst
		}
	};
	parameters.set(RadixSortParametersGpu{
		.keyCount = keyCount,
		.workgroupCount = workgroupCount
	});
	parameters.flush(device); // creates the buffer


	wgpu::BindGroup bindGroupA = device.createBindGroup(
		graphics::BindGroupDescriptor{
			.label = type::label<RadixBindGroup>(),
			.layout = *pipelineCache.load(
				RadixBindGroup::LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0,
					.buffer = keys,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 1,
					.buffer = values,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 2,
					.buffer = scratchKeys,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 3,
					.buffer = scratchValues,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 4,
					.buffer = histograms,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 5,
					.buffer = static_cast<wgpu::Buffer>(parameters),
					.offset = 0,
				},
			},
		});

	wgpu::BindGroup bindGroupB = device.createBindGroup(
		graphics::BindGroupDescriptor{
			.label = type::label<RadixBindGroup>(),
			.layout = *pipelineCache.load(
				RadixBindGroup::LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0,
					.buffer = scratchKeys,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 1,
					.buffer = scratchValues,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 2,
					.buffer = keys,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 3,
					.buffer = values,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 4,
					.buffer = histograms,
					.offset = 0,
				},
				wgpu::BindGroupEntry{
					.binding = 5,
					.buffer = static_cast<wgpu::Buffer>(parameters),
					.offset = 0,
				},
			},
		});

	return RadixResources{
		.keys = keys,
		.values = values,
		.scratchKeys = scratchKeys,
		.scratchValues = scratchValues,
		.parameters = std::move(parameters),
		.bindGroup = RadixBindGroup{ .bindGroups = { bindGroupA, bindGroupB } },
		.keyCount = keyCount,
		.workgroupCount = workgroupCount
	};
}

void sort(graphics::CommandEncoder& encoder,
	graphics::PipelineCache& pipelineCache, const RadixResources& resources)
{
	graphics::ComputePass pass = encoder.beginComputePass({});

	for (std::uint32_t passIndex = 0;
		passIndex < (std::numeric_limits<std::uint32_t>::digits +
			BITS_PER_PASS - 1u) / BITS_PER_PASS; ++passIndex)
	{
		// Build histograms.
		pass.encoder.SetPipeline(*pipelineCache.load(
			specialize_pipeline_build_histograms(passIndex)));
		pass.encoder.SetBindGroup(0,
			resources.bindGroup.bindGroups[passIndex % 2]);

		pass.encoder.DispatchWorkgroups(
			resources.workgroupCount);

		// Scan (prefix sum) histograms.
		pass.encoder.SetPipeline(*pipelineCache.load(
			specialize_pipeline_scan_histograms()));
		pass.encoder.SetBindGroup(0,
			resources.bindGroup.bindGroups[passIndex % 2]);

		pass.encoder.DispatchWorkgroups(1);

		// Scatter.
		pass.encoder.SetPipeline(*pipelineCache.load(
			specialize_pipeline_scatter_pairs(passIndex)));
		pass.encoder.SetBindGroup(0,
			resources.bindGroup.bindGroups[passIndex % 2]);

		pass.encoder.DispatchWorkgroups(resources.workgroupCount);
	}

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