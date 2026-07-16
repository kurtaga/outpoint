#include "engine/GaussianSplatPlugin.hpp"

#include "core/Assets.hpp"
#include "engine/Engine.hpp"
#include "engine/Plugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct GaussianSplatSettingsGpu
{
	float sigma = 3.0f;
	float dilation = 0.3f;
	float _pad0[2];
};
static_assert(sizeof(GaussianSplatSettingsGpu) % 16 == 0);

struct GaussianSplatViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussianSplatViewBindGroup>(),
		.entries = {
			VIEW_LAYOUT_ENTRY,
			graphics::layout_entry::uniform(1, wgpu::ShaderStage::Compute,
				sizeof(GaussianSplatSettingsGpu)),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct GaussiansBuffer
{
	wgpu::Buffer buffer;
	uint32_t count = 0;
};

struct GaussiansBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<GaussiansBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0,
				wgpu::ShaderStage::Compute, /*isReadOnly=*/true),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct SplatGpu
{
	glm::vec2 mean;
	glm::vec2 v1;
	glm::vec2 v2;
	float _pad0[2];
	glm::vec4 color;
};
static_assert(sizeof(SplatGpu) % 16 == 0);

struct SplatsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<SplatsBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(1, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(2, wgpu::ShaderStage::Compute),
			graphics::layout_entry::storage(3, wgpu::ShaderStage::Compute),
		},
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, gaussians] : registry.view<Gaussians>().each())
	{
		wgpu::Buffer buffer = device.createBuffer(wgpu::BufferDescriptor{
			.label = "gaussians",
			.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
			.size = gaussians.data.size() * sizeof(GaussianGpu),
		});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ gaussians.data }));

		wgpu::BindGroup bindGroup = device.createBindGroup(
			graphics::BindGroupDescriptor{
				.label = "gaussian_splats",
				.layout = *pipelineCache.load(GaussiansBindGroup::LAYOUT),
				.entries = std::array{
					graphics::entry::buffer(0, buffer),
				},
			});

		registry.emplace_or_replace<GaussiansBuffer>(entity,
			std::move(buffer), gaussians.data.size());
		registry.emplace_or_replace<GaussiansBindGroup>(entity,
			std::move(bindGroup));
	}

	registry.clear<Gaussians>();
}

graphics::ComputePipelineKeyDescriptor specialize_project_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/gaussian_splat/project.wgsl"),
	};
	
	return graphics::ComputePipelineKeyDescriptor{
		.label = "gaussian_splat_project",
		.layout = {
			GaussianSplatViewBindGroup::LAYOUT,
			ObjectBindGroup::LAYOUT,
			GaussiansBindGroup::LAYOUT,
			SplatsBindGroup::LAYOUT,
		},
		.shader = shader,
		.entryPoint = "compute",
		.constants = {
				{
					.key = "workgroup_size_x",
					.value = 256
				},
			},
		};
}

void draw(entt::registry& registry)
{

}

} // namespace anonymous

void GaussianSplatPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianSplatPlugin, VisibilityPlugin);
}

void GaussianSplatPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Draw>(draw);
}

} // namespace engine