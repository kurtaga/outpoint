#include "engine/ObjectPlugin.hpp"

#include "engine/Engine.hpp"

#include "renderer/DynamicBuffer.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/BindGroupPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct BindGroupHost
{
	entt::entity entity = entt::null;
};

void init(entt::registry& registry)
{
	auto& device = registry.ctx().get<renderer::Device>();

	registry.ctx().emplace<renderer::DynamicBuffer<ObjectUniform>>(
		device,
		device.limits().minUniformOffsetAlignmentBytes,
		renderer::BufferUsage::Uniform
		);

	registry.ctx().emplace<BindGroupHost>(registry.create());
}

void prepare_objects(entt::registry& registry)
{
	auto& buffer = registry.ctx().get<renderer::DynamicBuffer<ObjectUniform>>();

	buffer.reset();

	for (auto&& [entity, object] : registry.view<Object>().each())
	{
		uint32_t offset = buffer.push(
			ObjectUniform{
				.localToWorldMatrix = glm::mat4(object.localToWorldMatrix)
				});

		registry.emplace_or_replace<DynamicOffset<ObjectUniform>>(
			entity,
			offset
			);
	}

	if (buffer.flush())
	{
		entt::entity host = registry.ctx().get<BindGroupHost>().entity;

		registry.emplace_or_replace<BindGroup<PerObject>>(
			host,
			renderer::bg::buffer(
				0,
				buffer.buffer(),
				0,
				buffer.alignedSize()
				));
	}
}

} // anonymous namespace

namespace bind
{

void Binder<PerObject>::set(wgpu::RenderPassEncoder& pass, uint32_t slot,
	entt::registry& registry, entt::entity object)
{
	OP_ASSERT(registry.valid(object) && "Invalid entity");

	const entt::entity host = registry.ctx().get<BindGroupHost>().entity;

	const uint32_t offset =
		registry.get<DynamicOffset<ObjectUniform>>(object).offset;

	pass.SetBindGroup(
		slot,
		registry.get<BindGroup<PerObject>>(host).instance.handle(),
		1,
		&offset
		);
}

} // namespace bind

void ObjectPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
		"ObjectPlugin requires RenderPlugin");
}

void ObjectPlugin::build(Engine& engine)
{
	engine.addPlugin(BindGroupPlugin<PerObject>{});

	engine.addSystem<Render, Startup, &init>();
	engine.addSystem<Render, Prepare, &prepare_objects>();
}

} // namespace engine