#pragma once

#include <array>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "renderer/BindGroupLayout.hpp"
#include "engine/BindGroupPlugin.hpp"

namespace engine
{

class Engine;

struct Object
{
	glm::dmat4 localToWorldMatrix{ 1.0 };
};

struct ObjectUniform
{
	glm::mat4 localToWorldMatrix{ 1.0f };
};
static_assert(sizeof(ObjectUniform) % 16 == 0);

struct PerObject
{
	static constexpr std::array layoutEntries = {
		renderer::bgl::uniform(
			0,
			wgpu::ShaderStage::Vertex,
			sizeof(ObjectUniform),
			/*hasDynamicOffset=*/true
			)
	};
};

namespace bind
{

// PerObject lives on a shared host entity and binds with a dynamic offset,
// so it overrides the default binding.
template <>
struct Binder<PerObject>
{
	static void set(wgpu::RenderPassEncoder& pass, uint32_t slot,
		entt::registry& registry, entt::entity object);
};

} // namespace bind

struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine