#pragma once

#include <glm/glm.hpp>

#include "renderer/BufferSpan.hpp"
#include "engine/Engine.hpp"

namespace engine
{

inline constexpr entt::id_type PointCloudClass =
	entt::hashed_string::value("point_cloud");

struct Point
{
	glm::vec3 position;
	uint32_t rgba8;
};

struct PointCloud
{
	// TODO: main world component.
};

struct ExtractedPointCloud
{
	renderer::BufferSpan points;
	uint32_t count;
	float pointSpacingMeters = 1.0f;
	glm::dmat4 localToWorldMatrix{ 1.0 };
};

struct PointCloudPlugin
{
	float edlStrength = 0.0f;
	float edlRadius = 0.0f;

	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine
