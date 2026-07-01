#include "engine/ViewPlugin.hpp"

#include <array>

#include <glm/gtc/matrix_transform.hpp>
#include <webgpu/webgpu_cpp.h>

#include "graphics/Device.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void prepare_view_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		auto& valueBuffer =
			registry.get_or_emplace<graphics::ValueBuffer<ViewGpu>>(
				entity, graphics::ValueBufferDescriptor{ .label = "view" });

		// TODO: camera-relative rendering for large-world precision.
		const glm::mat3 inverseRotation = glm::transpose(view.rotationMatrix);
		const glm::vec3 viewPosition = glm::vec3(view.position);

		glm::mat4 worldToViewMatrix{ inverseRotation };
		worldToViewMatrix[3] =
			glm::vec4(-inverseRotation * viewPosition, 1.0f);

		const glm::mat4 worldToClipMatrix =
			view.viewToClipMatrix * worldToViewMatrix;

		valueBuffer.set(ViewGpu{
			.worldToViewMatrix = worldToViewMatrix,
			.viewToClipMatrix = view.viewToClipMatrix,
			.worldToClipMatrix = worldToClipMatrix,
			.position = glm::vec3(view.position),
			.forward = view.rotationMatrix[2] * -1.0f,
			.up = view.rotationMatrix[1],
			.nearPlane = view.nearPlane,
			.farPlane = view.farPlane,
			.width = static_cast<uint32_t>(view.viewport.width),
			.height = static_cast<uint32_t>(view.viewport.height),
			.focalLength = {
				view.viewToClipMatrix[0][0] *
					static_cast<float>(view.viewport.width) * 0.5f,
				view.viewToClipMatrix[1][1] *
					static_cast<float>(view.viewport.height) * 0.5f,
			},
		});

		valueBuffer.flush(device);
	}
}

void prepare_view_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, valueBuffer] :
		registry.view<graphics::ValueBuffer<ViewGpu>>().each())
	{
		if (registry.all_of<ViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<ViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<ViewBindGroup>(),
				.layout = *pipelineCache.load(ViewBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = static_cast<wgpu::Buffer>(valueBuffer),
						.offset = 0,
						.size = sizeof(ViewGpu),
					}
				},
			}));
	}
}

void ensure_texture(graphics::Device& device, wgpu::Texture& texture,
	wgpu::TextureView& view, uint32_t width, uint32_t height,
	wgpu::TextureFormat format, std::string_view label)
{
	if (texture && texture.GetWidth() == width &&
		texture.GetHeight() == height)
	{
		return; // target texture exists and doesn't need to be resized
	}

	texture = device.createTexture({
		.label = label,
		.usage = wgpu::TextureUsage::RenderAttachment |
			wgpu::TextureUsage::TextureBinding,
		.size = { width, height },
		.format = format,
	});

	view = texture.CreateView();
}

void prepare_view_targets(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		const auto width =
			static_cast<uint32_t>(std::round(view.viewport.width));
		const auto height =
			 static_cast<uint32_t>(std::round(view.viewport.height));
		if (width == 0 || height == 0)
		{
			continue;
		}

		auto& colorTargets = registry.get_or_emplace<ViewColorTargets>(entity);
		ensure_texture(device, colorTargets.textures[0], colorTargets.views[0],
			width, height, ViewColorTargets::FORMAT,
			type::label<ViewColorTargets>());
		ensure_texture(device, colorTargets.textures[1], colorTargets.views[1],
			width, height, ViewColorTargets::FORMAT,
			type::label<ViewColorTargets>());

		auto& depthTarget = registry.get_or_emplace<ViewDepthTarget>(entity);
		ensure_texture(device, depthTarget.texture, depthTarget.view,
			width, height, ViewDepthTarget::FORMAT,
			type::label<ViewDepthTarget>());
	}
}

} // anonymous namespace

void ViewPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ViewPlugin, RenderPlugin);
}

void ViewPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Prepare>(prepare_view_buffers);
	engine.addSystem<Render, Prepare>(prepare_view_bind_groups);
	engine.addSystem<Render, Prepare>(prepare_view_targets);
}

} // namespace engine