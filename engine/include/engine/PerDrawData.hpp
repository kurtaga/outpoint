#pragma once

#include <glm/glm.hpp>

namespace engine
{

struct PerDrawData
{
	glm::mat4 worldMatrix{ 1.0f };
};
static_assert(sizeof(PerDrawData) % 16 == 0);

} // namespace engine