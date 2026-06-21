#include "engine/ViewPlugin.hpp"

#include <array>

#include <glm/gtc/matrix_transform.hpp>
#include <webgpu/webgpu_cpp.h>

#include "graphics/Device.hpp"
#include "graphics/SingleBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void init_views(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (const entt::entity entity :
		registry.view<View>(entt::exclude<graphics::SingleBuffer<ViewUniform>>))
	{
		auto& buffer = registry.emplace<graphics::SingleBuffer<ViewUniform>>(
			entity, device,
			wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);

		std::array entries{
			wgpu::BindGroupEntry{
				.binding = 0,
				.buffer = static_cast<wgpu::Buffer>(buffer),
				.offset = 0,
				.size = buffer.size()
			}
		};

		registry.emplace<ViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "view",
				.layout = pipelineCache[pipelineCache.load(VIEW_LAYOUT_DESC)],
				.entries = entries,
			}));
	}
}

void prepare_views(entt::registry& registry)
{
	for (auto [entity, view, buffer] :
		registry.view<View, graphics::SingleBuffer<ViewUniform>>().each())
	{
		// TODO: camera-relative rendering for large-world precision.
		const glm::mat3 inverseRotation = glm::transpose(view.rotationMatrix);
		const glm::vec3 viewPosition = glm::vec3(view.position);

		glm::mat4 worldToViewMatrix(inverseRotation);
		worldToViewMatrix[3] = glm::vec4(-inverseRotation * viewPosition, 1.0f);

		const glm::mat4 worldToClipMatrix =
			view.viewToClipMatrix * worldToViewMatrix;

		buffer.set(ViewUniform{
			.worldToViewMatrix = worldToViewMatrix,
			.viewToClipMatrix = view.viewToClipMatrix,
			.worldToClipMatrix = worldToClipMatrix,
			.position = glm::vec3(view.position),
			.forward = view.rotationMatrix[2] * -1.0f,
			.up = view.rotationMatrix[1],
			.width = static_cast<uint32_t>(view.viewport.width),
			.height = static_cast<uint32_t>(view.viewport.height),
		});
		buffer.flush();
	}
}

} // anonymous namespace

void ViewPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ViewPlugin, RenderPlugin);
}

void ViewPlugin::build(Engine& engine)
{
	entt::registry& registry = engine.registry<Render>();
	auto& device = registry.ctx().get<graphics::Device>();

	// registry.ctx().emplace<ViewBindGroupLayout>(
	// 	device.createBindGroupLayout(VIEW_LAYOUT_DESC));

	engine.addSystem<Render, Prepare>(init_views);
	engine.addSystem<Render, Prepare>(prepare_views);
}

} // namespace engine
