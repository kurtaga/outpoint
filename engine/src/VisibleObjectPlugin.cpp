#include "engine/VisibleObjectPlugin.hpp"

#include <array>

#include "graphics/Device.hpp"
#include "graphics/VectorBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

// Main: clear the per-view stores before writers (e.g. TilesPlugin) repopulate
// them. Mirrors reset_visibility for VisibleEntities.
void reset_visible_objects(entt::registry& registry)
{
	for (auto [entity, visible] : registry.view<VisibleObjects>().each())
	{
		visible.byEntity.clear();
	}
}

// Render: copy each camera's VisibleObjects across worlds, remapping the object
// keys from main to render entities so they join the render visible set.
void extract_visible_objects(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [entity, renderVisible] :
		renderRegistry.view<RenderVisibleObjects>().each())
	{
		renderVisible.byEntity.clear();
		renderVisible.offset.clear();
	}

	for (auto [mainCamera, mainVisible, renderEntity] :
		mainRegistry.view<VisibleObjects, RenderEntity>().each())
	{
		auto& renderVisible =
			renderRegistry.get_or_emplace<RenderVisibleObjects>(renderEntity);

		for (const auto& [mainObject, visibleObject] : mainVisible.byEntity)
		{
			if (const auto* renderObject =
				mainRegistry.try_get<RenderEntity>(mainObject))
			{
				renderVisible.byEntity[*renderObject] = visibleObject;
			}
		}
	}
}

// Render: pack one VisibleObjectGpu slot per (view, object) in the visible set,
// recording each slot's byte offset for the draw's dynamic offset. Objects
// without an explicit transition get the default (None, 1.0).
void prepare_visible_object_buffer(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& buffer =
		registry.ctx().get<graphics::VectorBuffer<VisibleObjectGpu>>();

	buffer.clear();

	for (auto [cameraEntity, renderVisibleEntities] :
		registry.view<RenderVisibleEntities>().each())
	{
		auto& visibleObjects =
			registry.get_or_emplace<RenderVisibleObjects>(cameraEntity);
		visibleObjects.offset.clear();

		for (const auto& [classId, entities] : renderVisibleEntities.entities)
		{
			for (const entt::entity entity : entities)
			{
				VisibilityTransition transition;
				if (const auto it = visibleObjects.byEntity.find(entity);
					it != visibleObjects.byEntity.end())
				{
					transition = it->second.transition;
				}

				const std::uint32_t index = buffer.push(VisibleObjectGpu{
					.transitionState =
						static_cast<std::uint32_t>(transition.state),
					.transitionPercentage = transition.percentage,
				});

				visibleObjects.offset[entity] = index *
					static_cast<std::uint32_t>(sizeof(VisibleObjectGpu));
			}
		}
	}

	buffer.flush(device);
}

// Render: build the combined object + visible-object bind group, rebuilding
// only when either underlying buffer's handle changes.
void prepare_visible_object_bind_group(entt::registry& registry)
{
	auto& objectBuffer =
		registry.ctx().get<graphics::VectorBuffer<ObjectGpu>>();
	auto& visibleObjectBuffer =
		registry.ctx().get<graphics::VectorBuffer<VisibleObjectGpu>>();

	if (objectBuffer.empty() || visibleObjectBuffer.empty())
	{
		return;
	}

	const wgpu::Buffer object = static_cast<wgpu::Buffer>(objectBuffer);
	const wgpu::Buffer visibleObject =
		static_cast<wgpu::Buffer>(visibleObjectBuffer);

	auto* existing = registry.ctx().find<VisibleObjectBindGroup>();
	if (existing &&
		existing->currentObjectBuffer.Get() == object.Get() &&
		existing->currentVisibleObjectBuffer.Get() == visibleObject.Get())
	{
		return; // buffers unchanged, reuse bind group
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	registry.ctx().insert_or_assign<VisibleObjectBindGroup>(
		VisibleObjectBindGroup{
			.currentObjectBuffer = object,
			.currentVisibleObjectBuffer = visibleObject,
			.bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<VisibleObjectBindGroup>(),
				.layout = *pipelineCache.load(VisibleObjectBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = object,
						.offset = 0,
						.size = sizeof(ObjectGpu),
					},
					wgpu::BindGroupEntry{
						.binding = 2,
						.buffer = visibleObject,
						.offset = 0,
						.size = sizeof(VisibleObjectGpu),
					},
				},
			})});
}

} // anonymous namespace

void VisibleObjectPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(VisibleObjectPlugin, VisibilityPlugin);
	OP_REQUIRE_PLUGIN(VisibleObjectPlugin, ObjectPlugin);
}

void VisibleObjectPlugin::build(Engine& engine)
{
	engine.registry<Render>().ctx()
		.emplace<graphics::VectorBuffer<VisibleObjectGpu>>(
			graphics::VectorBufferDescriptor{ .label = "visible_object" });

	OP_ADD_SYSTEM(Main, PostUpdate, reset_visible_objects)
		.before<VisibilitySet>();

	OP_ADD_SYSTEM(Render, Extract, extract_visible_objects);
	OP_ADD_SYSTEM(Render, Prepare, prepare_visible_object_buffer);
	OP_ADD_SYSTEM(Render, Prepare, prepare_visible_object_bind_group);
}

} // namespace engine
