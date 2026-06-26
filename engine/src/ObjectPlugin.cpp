#include "engine/ObjectPlugin.hpp"

#include <array>

#include "graphics/Device.hpp"
#include "graphics/DynamicBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/TransformPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void sync_object(entt::registry& mainRegistry, entt::entity entity)
{
	mainRegistry.emplace<SyncToRender>(entity);
}

void extract_objects(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, transform, renderEntity] :
		mainRegistry.view<Object, GlobalTransform, RenderEntity>().each())
	{
		renderRegistry.emplace_or_replace<ExtractedObject>(renderEntity.entity,
			ExtractedObject{ .worldMatrix = transform.matrix });
	}
}

void prepare_objects(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	// auto& layout = registry.ctx().get<ObjectBindGroupLayout>().layout;
	auto& buffer = registry.ctx().get<graphics::DynamicBuffer<ObjectUniform>>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	buffer.reset();

	for (auto [entity, extracted] : registry.view<ExtractedObject>().each())
	{
		const uint32_t offset = buffer.push(ObjectUniform{
			.modelMatrix = glm::mat4(extracted.worldMatrix),
		});

		registry.emplace_or_replace<ObjectOffset>(entity, ObjectOffset{ offset });
	}

	const bool reallocated = buffer.flush();

	if (buffer.empty())
	{
		return;
	}

	if (!registry.ctx().contains<ObjectBindGroup>() || reallocated)
	{
		std::array entries{
			wgpu::BindGroupEntry{
				.binding = 0,
				.buffer = static_cast<wgpu::Buffer>(buffer),
				.offset = 0,
				.size = sizeof(ObjectUniform)
			}
		};

		registry.ctx().insert_or_assign<ObjectBindGroup>(
			ObjectBindGroup{
				device.createBindGroup(graphics::BindGroupDescriptor{
					.label = type::label<ObjectBindGroup>(),
					.layout = *pipelineCache.load(ObjectBindGroup::LAYOUT),
					.entries = entries,
				})});
	}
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
		.connect<&sync_object>();

	entt::registry& registry = engine.registry<Render>();
	auto& device = registry.ctx().get<graphics::Device>();

	// registry.ctx().emplace<ObjectBindGroupLayout>(
	// 	device.createBindGroupLayout(OBJECT_LAYOUT_DESC));

	registry.ctx().emplace<graphics::DynamicBuffer<ObjectUniform>>(
		device,
		device.limits().minUniformBufferOffsetAlignment,
		wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
		"object"
		);

	engine.addSystem<Render, Extract>(extract_objects);
	engine.addSystem<Render, Prepare>(prepare_objects);
}

} // namespace engine