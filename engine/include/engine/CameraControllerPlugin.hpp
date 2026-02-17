#pragma once

#include <glm/glm.hpp>

#include "core/Rect.hpp"

namespace engine
{

struct GlobeCameraController
{
	glm::dvec3 target{ 0.0 };

	double distanceFromTarget = 1000.0;

	float yaw = 0.0f;
	float pitch = glm::radians(-45.0f);

	glm::vec2 panVelocity{ 0.0f };
	glm::vec2 orbitVelocity{ 0.0f };
	float zoomVelocity = 0.0f;

	bool dragging = false;
	double lastPointerX = 0.0;
	double lastPointerY = 0.0;
};

struct GlobeCameraControllerSettings
{
	// Mouse sensitivity.
	float panSensitivity = 0.002f;
	float orbitSensitivity = 0.005f;
	float zoomSensitivity = 0.1f;

	// Keyboard speeds.
	float panRate = 1.0f;
	float orbitRate = 1.5f;
	float zoomRate = 2.0f;

	// Constraints.
	float minPitch = glm::radians(-89.0f);
	float maxPitch = glm::radians(-1.0f);
	double minDistanceFromTarget = 10.0;
	double maxDistanceFromTarget = 50000000.0;

	// Damping.
	float dampingFactor = 8.0f;
};

} // namespace engine