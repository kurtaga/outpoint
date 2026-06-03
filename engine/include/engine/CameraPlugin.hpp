#pragma once

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "math/Rect.hpp"
#include "renderer/Viewport.hpp"
#include "renderer/DynamicBuffer.hpp"
#include "renderer/BindGroup.hpp"
#include "engine/Relation.hpp"

namespace engine
{

class Engine;

struct Camera
{
	// Integer to allow negative values for ordering.
	int32_t order = 0;

	// Normalized viewport.
	math::Rect viewport{ 0.0f, 0.0f, 1.0f, 1.0f };
};

struct ActiveCamera
{
};

// Relation tag.
struct RendersTo
{
};

template<>
struct RelationTraits<RendersTo>
{
	static constexpr bool multi_source = true;
};

struct PerspectiveProjection
{
	float verticalFov = glm::radians(60.0f);

	float nearPlane = 0.1f; 
	float farPlane = 1000.0f;
};

struct ExtractedCamera
{
	int32_t order = 0;
};

struct View
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 rotationMatrix{ 1.0f }; // not a space-to-space transform
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix

	renderer::Viewport viewport;
};

// GPU uniform data for a view (std140 layout).
struct ViewUniform
{
	glm::mat4 worldToViewMatrix{ 1.0f }; // view matrix
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix
	glm::mat4 worldToClipMatrix{ 1.0f }; // view projection matrix
	glm::mat4 viewToWorldMatrix{ 1.0f }; // inverse view matrix
	glm::mat4 clipToViewMatrix{ 1.0f }; // inverse projection matrix
	glm::mat4 clipToWorldMatrix{ 1.0f }; // inverse view projection matrix

	glm::vec3 position{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad1 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad2 = 0.0f;

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;
	float _pad3[2] = { 0.0f };

	uint32_t width = 1;
	uint32_t height = 1;
	float _pad4[2] = { 0.0f };

	// Focal length in pixels.
	glm::vec2 focal{ 0.0f };
	float _pad5[2] = { 0.0f };
};
static_assert(sizeof(ViewUniform) % 16 == 0);

struct PerView
{
	static constexpr std::array entries = {
		renderer::bgl::uniform(
			0,
			wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
			sizeof(ViewUniform),
			/*dynamic=*/false
			)
	};
};

namespace bind
{

void view(wgpu::RenderPassEncoder& pass, uint32_t group, entt::handle view);

} // namespace bind

struct CameraPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine