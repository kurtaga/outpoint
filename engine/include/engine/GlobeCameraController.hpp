#pragma once

#include <glm/glm.hpp>

#include "platform/InputCodes.hpp"

namespace engine
{

struct LocalTransform;
struct CameraControllerInput;

struct GlobeCameraControllerControls
{
	platform::MouseButton panButton = platform::MouseButton::Left;
	platform::MouseButton orbitButton = platform::MouseButton::Right;

	float zoomSensitivity = 0.15f;
	float orbitSensitivity = 0.25f;
};

// TODO: separate state (component) from
// the update function (its a system) or make it static?
struct GlobeCameraController
{
	GlobeCameraControllerControls controls{};

	glm::dvec3 target { 0.0 };
	double distance = 1.0;
	float yawDeg = 0.0f; // around local-up
	float pitchDeg = 0.0f;

	// TODO: smooth (lerp) movement.

	LocalTransform update(const LocalTransform& localTransform,
		const CameraControllerInput& input);
};

} // namespace engine