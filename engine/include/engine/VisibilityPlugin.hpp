#pragma once

#include <vector>

#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct VisibilityClass
{
	entt::id_type id = 0;
};

struct VisibleEntities
{
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;
};

struct RenderVisibleEntities
{
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;
};

struct VisibilityPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
