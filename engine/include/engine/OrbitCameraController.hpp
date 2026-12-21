#pragma once

#include <glm/glm.hpp>

#include "platform/InputCodes.hpp"

namespace engine
{

struct LocalTransform;
struct CameraControllerInput;

struct OrbitCameraControllerControls
{
	platform::MouseButton panButton = platform::MouseButton::Right;
	platform::MouseButton orbitButton = platform::MouseButton::Left;

	double minDistance = 0.1;
	double maxDistance = std::numeric_limits<double>::infinity();

	// Interpret "dollyFactor" as lower the distance to
	// what percentage of current distance each mouse wheel delta.
	// For example, at 0.9 for one mouse wheel movement we will be 10% closer.
	// NOTE: "to dolly" is also known as "to zoom",
	// but technically "dolly" is more correct.
	float dollyFactor = 0.9f; // per second
	float orbitSensitivity = 0.25f;
	float panSensitivity = 0.02f;
};

struct OrbitCameraController
{
	OrbitCameraControllerControls controls{};

	glm::dvec3 pivot = {};
	double distance = 1.0;
	// Face -y axis.
	float yawDeg = -90.0;
	float pitchDeg = 0.0;

	LocalTransform update(
		const LocalTransform& current, const CameraControllerInput& input);
};

} // namespace engine
