#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "renderer/Device.hpp"
#include "renderer/Surface.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "engine/Engine.hpp"
#include "engine/detail/RenderCaches.hpp"
#include "engine/CameraPlugin.hpp"

namespace engine
{

// Resource in ctx: buffer + bind group for all views.
// Layout is stored in BindGroupLayoutCache (PER_VIEW_LAYOUT_ID).
struct ViewUniforms
{
	renderer::DynamicBuffer<PerView> buffer;
	renderer::BindGroup bindGroup;
};

// Component on view entities: offset into ViewUniforms buffer.
struct ViewUniformOffset
{
	uint64_t offset = 0;
};

// Cache ID for the per-view layout.
using namespace entt::literals;
constexpr auto PER_VIEW_LAYOUT_ID = "per_view_layout"_hs;

namespace system
{

// Build PerView uniforms from extracted cameras, push to buffer.
inline void prepare_view_uniforms(entt::registry& renderWorld)
{
	auto& device = renderWorld.ctx().get<renderer::Device>();
	auto& surface = renderWorld.ctx().get<renderer::Surface>();

	// Get or create ViewUniforms resource.
	if (!renderWorld.ctx().contains<ViewUniforms>())
	{
		auto& layoutCache = renderWorld.ctx().get<BindGroupLayoutCache>();

		// Create layout if not cached.
		if (!layoutCache.contains(PER_VIEW_LAYOUT_ID))
		{
			wgpu::BindGroupLayoutEntry entries[] = {
				renderer::bgl::uniform(0,
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
					sizeof(PerView), true)  // dynamic offset
			};
			layoutCache.load(PER_VIEW_LAYOUT_ID, device,
				renderer::BindGroupLayoutDesc{
					.entries = entries,
					.label = "PerViewLayout"
				});
		}

		renderWorld.ctx().emplace<ViewUniforms>(ViewUniforms{
			.buffer = renderer::DynamicBuffer<PerView>(
				device.limits().minUniformOffsetAlignmentBytes)
		});
	}

	auto& viewUniforms = renderWorld.ctx().get<ViewUniforms>();
	viewUniforms.buffer.reset();

	uint32_t width = surface.width();
	uint32_t height = surface.height();

	auto cameras = renderWorld.view<ExtractedCamera, ExtractedView>();

	// Reserve space.
	uint32_t cameraCount = 0;
	for ([[maybe_unused]] auto e : cameras) ++cameraCount;
	viewUniforms.buffer.reserve(cameraCount);

	for (auto [entity, camera, view] : cameras.each())
	{
		// Build view matrix from position and rotation.
		glm::mat4 viewMatrix = glm::mat4(glm::transpose(view.rotationMatrix));
		viewMatrix[3] = glm::vec4(
			-view.rotationMatrix * glm::vec3(view.position), 1.0f);

		glm::mat4 vp = view.projectionMatrix * viewMatrix;

		PerView perView{
			.viewMatrix = viewMatrix,
			.projectionMatrix = view.projectionMatrix,
			.viewProjectionMatrix = vp,
			.inverseViewMatrix = glm::inverse(viewMatrix),
			.inverseProjectionMatrix = glm::inverse(view.projectionMatrix),
			.inverseViewProjectionMatrix = glm::inverse(vp),
			.position = glm::vec3(view.position),
			.forward = -glm::vec3(view.rotationMatrix[2]),
			.up = glm::vec3(view.rotationMatrix[1]),
			.nearPlane = camera.nearPlane,
			.farPlane = camera.farPlane,
			.width = width,
			.height = height,
			.focal = {
				view.projectionMatrix[0][0] * width * 0.5f,
				view.projectionMatrix[1][1] * height * 0.5f
			}
		};

		uint64_t offset = viewUniforms.buffer.push(perView);
		renderWorld.emplace_or_replace<ViewUniformOffset>(entity,
			ViewUniformOffset{ .offset = offset });
	}

	// Flush to GPU.
	viewUniforms.buffer.flush(device);
}

// Create/recreate bind group for view uniforms.
inline void prepare_view_bind_group(entt::registry& renderWorld)
{
	if (!renderWorld.ctx().contains<ViewUniforms>())
	{
		return;
	}

	auto& device = renderWorld.ctx().get<renderer::Device>();
	auto& layoutCache = renderWorld.ctx().get<BindGroupLayoutCache>();
	auto& viewUniforms = renderWorld.ctx().get<ViewUniforms>();

	if (!viewUniforms.buffer.hasBuffer() || viewUniforms.buffer.empty())
	{
		return;
	}

	// Get layout from cache.
	auto& layout = *layoutCache[PER_VIEW_LAYOUT_ID];

	// Recreate bind group each frame (cheap, buffer may have changed).
	wgpu::BindGroupEntry entries[] = {
		renderer::bg::buffer(0, viewUniforms.buffer.buffer(), 0, sizeof(PerView))
	};

	viewUniforms.bindGroup = device.createBindGroup(layout, {
		.entries = entries,
		.label = "ViewUniformsBindGroup"
	});
}

} // namespace system

struct ViewPlugin
{
	void build(Engine& engine)
	{
		engine.addSystem<Stage::Prepare>([&]() {
			system::prepare_view_uniforms(engine.renderWorld);
		});

		engine.addSystem<Stage::Prepare>([&]() {
			system::prepare_view_bind_group(engine.renderWorld);
		});
	}
};

} // namespace engine
