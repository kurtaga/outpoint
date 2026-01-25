#pragma once

#include <glm/glm.hpp>

namespace engine
{

// TODO: rename to PerViewData.
struct PerFrameData
{
	glm::mat4 viewMatrix{ 1.0f };
	glm::mat4 projectionMatrix{ 1.0f };
	glm::mat4 viewProjectionMatrix{ 1.0f };
	glm::vec3 cameraPosition{ 0.0f };
	float _pad0 = 0.0f;
};
static_assert(sizeof(PerFrameData) % 16 == 0);

} // namespace engine