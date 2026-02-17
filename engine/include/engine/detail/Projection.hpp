#pragma once

#include <glm/>

namespace engine
{

struct PerspectiveProjection
{
	float verticalFov = glm::radians(60.0f);

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;
};

} // namespace engine