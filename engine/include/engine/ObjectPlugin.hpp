#pragma once

#include <array>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "renderer/BindGroupLayout.hpp"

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
	static constexpr std::array entries = {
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

void object(wgpu::RenderPassEncoder& pass, uint32_t group, entt::handle object);

} // namespace bind

struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine