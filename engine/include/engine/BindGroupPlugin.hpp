#pragma once

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderCaches.hpp"

namespace engine
{

template <typename T>
struct DynamicOffset
{
	uint32_t offset = 0;
};

template <typename BindGroupLayout>
struct BindGroup
{
	std::vector<wgpu::BindGroupEntry> entries;
	renderer::BindGroup instance;

	BindGroup() = default;

	template <std::same_as<wgpu::BindGroupEntry>... Entries>
	BindGroup(Entries... entries_)
		: entries{ entries_... }
	{
		static_assert(sizeof...(Entries) == BindGroupLayout::layoutEntries.size(),
			"Entry count does not match");
	}
};

namespace bind
{

// How a BindGroup<T> is bound to a render pass.
template <typename T>
struct Binder
{
	static void set(wgpu::RenderPassEncoder& pass, uint32_t slot,
		entt::registry& registry, entt::entity entity)
	{
		OP_ASSERT(registry.valid(entity) && "Invalid entity");

		pass.SetBindGroup(slot,
			registry.get<BindGroup<T>>(entity).instance.handle(), 0, nullptr);
	}
};

template <typename T, typename... Args>
void group(wgpu::RenderPassEncoder& pass, uint32_t slot, Args&&... args)
{
	Binder<T>::set(pass, slot, std::forward<Args>(args)...);
}

} // namespace bind

namespace detail
{

template <typename BindGroupLayout>
void build_bind_group_layouts(entt::registry& registry,
	BindGroupLayoutCache& bindGroupLayouts)
{
	auto& device = registry.ctx().get<renderer::Device>();

	bindGroupLayouts.load(
		type::id<BindGroupLayout>(),
		device,
		renderer::BindGroupLayoutDesc{
			.entries = BindGroupLayout::layoutEntries,
			.label = type::label<BindGroupLayout>()
		});
}

template <typename BindGroupLayout>
void build_dirty_bind_groups(entt::registry& registry,
	BindGroupLayoutCache& bindGroupLayouts)
{
	auto& changed =
		registry.storage<entt::reactive>(type::id<BindGroupLayout>());

	if (changed.empty())
	{
		return;
	}

	auto& device = registry.ctx().get<renderer::Device>();
	auto& bindGroupLayout = *bindGroupLayouts[type::id<BindGroupLayout>()];

	for (auto entity : changed)
	{
		auto& bindGroup = registry.get<BindGroup<BindGroupLayout>>(entity);

		bindGroup.instance = device.createBindGroup(
			bindGroupLayout,
			renderer::BindGroupDesc{
				.entries = bindGroup.entries,
				// .label = label<BindGroupLayout>()
			});
	}

	changed.clear();
}

} // namespace detail

template <typename BindGroupLayout>
struct BindGroupPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
			"BindGroupPlugin requires RenderPlugin");
	}

	void build(Engine& engine)
	{
		engine.registry<Render>()
			.storage<entt::reactive>(type::id<BindGroupLayout>())
				.template on_construct<BindGroup<BindGroupLayout>>()
				.template on_update<BindGroup<BindGroupLayout>>();

		engine.addSystem<Render, PostStartup,
			&detail::build_bind_group_layouts<BindGroupLayout>>();
		engine.addSystem<Render, Build,
			&detail::build_dirty_bind_groups<BindGroupLayout>>();
	}
};

} // namespace engine
