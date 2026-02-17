#pragma once

#include <vector>

#include <entt/entt.hpp>

namespace engine
{

struct Parent
{
	entt::entity entity;
};

struct Children
{
	std::vector<entt::entity> entities;
};

}