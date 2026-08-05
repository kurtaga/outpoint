#include "engine/ObjectPlugin.hpp"

#include <array>
#include <vector>

#include "graphics/Device.hpp"
#include "graphics/VectorBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "math/DoubleFloat.hpp"

namespace engine
{

namespace // anonymous
{

struct ObjectFreeIndices
{
	std::vector<std::uint32_t> indices;

	operator std::vector<std::uint32_t>&() { return indices; }
};

void on_object_construct(entt::registry& mainRegistry, entt::entity entity)
{
	mainRegistry.emplace<SyncToRender>(entity);
}

void on_object_index_destroy(entt::registry& renderRegistry,
	entt::entity entity)
{
	renderRegistry.ctx().get<ObjectFreeIndices>().indices.push_back(
		renderRegistry.get<ObjectIndex>(entity).index);
}

void extract_objects(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, worldTransform, renderEntity] :
		mainRegistry.view<Object, WorldTransform, RenderEntity>().each())
	{
		renderRegistry.emplace_or_replace<ExtractedObject>(renderEntity,
			worldTransform.localToWorld);
	}
}

void prepare_object_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& arrayBuffer =
		registry.ctx().get<graphics::VectorBuffer<ObjectGpu>>();
	auto& freeIndices = registry.ctx().get<ObjectFreeIndices>();

	for (auto [entity, exObject] : registry.view<ExtractedObject>().each())
	{
		const math::DoubleFloat<3> position{ glm::dvec3(
			exObject.localToWorld[3]) };

		// Safe to cast (translation encoded in position).
		glm::mat4 rotationScale =
			static_cast<glm::mat4>(exObject.localToWorld);

		rotationScale[3] =
			glm::vec4(0.0f, 0.0f, 0.0f, 1.0f); // cancel in-matrix position

		const ObjectGpu uniform{
			.translationHigh = position.high,
			.translationLow = position.low,
			.localToWorldLinear = rotationScale,
		};

		if (const auto* slot = registry.try_get<ObjectIndex>(entity))
		{
			arrayBuffer.set(slot->index, uniform);
			continue;
		}

		// New object.
		std::uint32_t index;
		if (!freeIndices.indices.empty())
		{
			// Recycle the index.
			index = freeIndices.indices.back();
			freeIndices.indices.pop_back();
			arrayBuffer.set(index, uniform);
		}
		else
		{
			// Push.
			index = arrayBuffer.push(uniform);
		}

		registry.emplace<ObjectIndex>(entity, ObjectIndex{ index });
	}

	// TODO: currently writing each frame.
	// Eventually it must only write when data changes.
	arrayBuffer.flush(device);
}

void prepare_object_bind_groups(entt::registry& registry)
{
	auto& arrayBuffer =
		registry.ctx().get<graphics::VectorBuffer<ObjectGpu>>();

	if (arrayBuffer.empty())
	{
		return;
	}

	const wgpu::Buffer buffer = static_cast<wgpu::Buffer>(arrayBuffer);

	auto* existing = registry.ctx().find<ObjectBindGroup>();
	if (existing &&
		existing->currentBuffer.Get() == buffer.Get())
	{
		return; // buffer unchanged, reuse bind groups
	}

	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	registry.ctx().insert_or_assign<ObjectBindGroup>(ObjectBindGroup{
		.currentBuffer = buffer,
		.bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
			.label = type::label<ObjectBindGroup>(),
			.layout = *pipelineCache.load(ObjectBindGroup::LAYOUT),
			.entries = std::array{
				wgpu::BindGroupEntry{
					.binding = 0,
					.buffer = buffer,
					.offset = 0,
					.size = sizeof(ObjectGpu)
				}
			},
		})});

	// registry.ctx().insert_or_assign<ObjectsBindGroup>(
	// 	ObjectsBindGroup{
	// 		.bindGroup = device.createBindGroup(graphics::BindGroupDescriptor{
	// 			.label = type::label<ObjectsBindGroup>(),
	// 			.layout = *pipelineCache.load(ObjectsBindGroup::LAYOUT),
	// 			.entries = std::array{
	// 				wgpu::BindGroupEntry{
	// 					.binding = 0,
	// 					.buffer = buffer,
	// 					.offset = 0,
	// 					.size = buffer.GetSize()
	// 				}
	// 			},
	// 		})
	// 	});

}

} // anonymous namespace

void ObjectPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ObjectPlugin, ExtractPlugin);
	OP_REQUIRE_PLUGIN(ObjectPlugin, TransformPlugin);
}

void ObjectPlugin::build(Engine& engine)
{
	engine.registry<Main>().on_construct<Object>()
		.connect<&on_object_construct>();

	entt::registry& registry = engine.registry<Render>();

	registry.ctx().emplace<graphics::VectorBuffer<ObjectGpu>>(
		graphics::VectorBufferDescriptor{ .label = "object" });
	registry.ctx().emplace<ObjectFreeIndices>();

	registry.on_destroy<ObjectIndex>().connect<&on_object_index_destroy>();

	OP_ADD_SYSTEM(Render, Extract, extract_objects);
	OP_ADD_SYSTEM(Render, Prepare, prepare_object_buffers);
	OP_ADD_SYSTEM(Render, Prepare, prepare_object_bind_groups);
}

} // namespace engine