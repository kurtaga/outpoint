#pragma once

#include <span>

#include <glm/glm.hpp>

#include "ecs/Entity.hpp"

namespace ecs
{

class World;

} // namespace ecs

namespace renderer
{

class Device;

} // namespace renderer

namespace engine
{

struct Point;
struct Gaussian;

// Factory functions for creating entities with components.
namespace factory
{

// Creates a point cloud entity in the world from points and transform.
// pointSpacingMeters: average spacing between points, used for CLOD.
// hiddenOnCreation: show or hide entity when spawned.
ecs::Entity create_point_cloud(renderer::Device& device, ecs::World& world,
	std::span<const Point> points, const glm::dmat4& worldMatrix,
	float pointSpacingMeters = 1.0f, ecs::Entity parent = ecs::NullEntity,
	bool hiddenOnCreation = false);

ecs::Entity create_gaussian_splat(renderer::Device& device, ecs::World& world,
	std::span<const Gaussian> gaussians, const glm::dmat4& worldMatrix,
	ecs::Entity parent = ecs::NullEntity, bool hiddenOnCreation = false);

// Shows an entity (removes Hidden tag if present).
void show(ecs::World& world, ecs::Entity entity);

// Hides an entity (adds Hidden tag if not present).
void hide(ecs::World& world, ecs::Entity entity);

} // namespace factory

} // namespace engine
