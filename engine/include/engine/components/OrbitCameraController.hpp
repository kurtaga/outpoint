#pragma once

#include <glm/glm.hpp>

namespace engine
{

// Orbit camera controller component.
struct OrbitCameraController
{
	// State (target in double precision for ECEF coordinates)
	glm::dvec3 target{ 0.0 };
	float yaw = 0.0f;
	float pitch = glm::radians(-0.0f);
	float distance = -10.0f;

	// Mouse sensitivity
	float orbitSensitivity = 0.005f;
	float panSensitivity = 0.002f;
	float zoomSensitivity = 0.1f;

	// Keyboard speeds
	float panSpeed = 1.0f;
	float orbitSpeed = 1.5f;
	float zoomSpeed = 2.0f;

	// Constraints
	float minPitch = glm::radians(-89.0f);
	float maxPitch = glm::radians(-1.0f);
	float minDistance = 0.1f;
	float maxDistance = 1000000.0f;

	// Damping
	float damping = 8.0f;

	// Velocities (internal)
	glm::vec3 panVelocity{ 0.0f };
	glm::vec2 orbitVelocity{ 0.0f };
	float zoomVelocity = 0.0f;

	// Input state (internal)
	bool dragging = false;
	double lastPointerX = 0.0;
	double lastPointerY = 0.0;
};

} // namespace engine