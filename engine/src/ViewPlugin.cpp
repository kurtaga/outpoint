#include "engine/ViewPlugin.hpp"

#include <array>

#include <glm/gtc/matrix_transform.hpp>
#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/SingleBuffer.hpp"
#include "renderer/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void init_views(entt::registry& registry)
{
	auto& device = registry.ctx().get<renderer::Device>();
	auto& pipelineCache = registry.ctx().get<renderer::PipelineCache>();

	for (const entt::entity entity :
		registry.view<View>(entt::exclude<renderer::SingleBuffer<ViewUniform>>))
	{
		auto& buffer = registry.emplace<renderer::SingleBuffer<ViewUniform>>(
			entity, device,
			wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);

		registry.emplace<ViewBindGroup>(entity,
			device.createBindGroup(
				pipelineCache.getOrCreateBindGroupLayout(VIEW_LAYOUT_DESC),
				std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = static_cast<wgpu::Buffer>(buffer),
						.offset = 0,
						.size = buffer.size()
					}
				},
				"view"
				));
	}
}

void prepare_views(entt::registry& registry)
{
	for (auto [entity, view, buffer] :
		registry.view<View, renderer::SingleBuffer<ViewUniform>>().each())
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
	auto& device = registry.ctx().get<renderer::Device>();

	// registry.ctx().emplace<ViewBindGroupLayout>(
	// 	device.createBindGroupLayout(VIEW_LAYOUT_DESC));

	engine.addSystem<Render, Prepare>(init_views);
	engine.addSystem<Render, Prepare>(prepare_views);
}

} // namespace engine
