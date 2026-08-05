#include "engine/FlyCameraController.hpp"

#include <cmath>

#include "engine/CameraControllerPlugin.hpp"

namespace engine
{

// TODO: this should be a shared constexpr somewhere central.
constexpr glm::dvec3 WORLD_UP{ 0.0, 0.0, 1.0 };

// FIXME: WORLD_UP and the movement directions are world-space axes,
// yet they are applied to a position read from localToParent. That only
// holds while the camera is parentless (then localToParent == localToWorld).
LocalTransform FlyCameraController::update(const LocalTransform& current,
	const CameraControllerInput& input)
{
	if (input.mouseButtonState.isPressed(controls.lookButton))
	{
		yawDeg += static_cast<float>(
			input.mouseMotion.deltaX * controls.lookSensitivity);
		pitchDeg -= static_cast<float>(
			input.mouseMotion.deltaY * controls.lookSensitivity);
	}

	pitchDeg = glm::clamp(pitchDeg, -90.0f, 90.0f);

	const double yawRad = glm::radians(yawDeg);
	const double pitchRad = glm::radians(pitchDeg);

	const glm::dvec3 right{ std::cos(yawRad), 0.0, std::sin(yawRad) };
	const glm::dvec3 forwardFlat{ std::sin(yawRad), 0.0, -std::cos(yawRad) };
	const glm::dvec3 forward =
		forwardFlat * std::cos(pitchRad) + WORLD_UP * std::sin(pitchRad);
	const glm::dvec3 up = glm::cross(right, forward);

	glm::dvec3 direction{ 0.0 };
	if (input.keyState.isPressed(controls.moveForwardKey))
	{
		direction += forwardFlat;
	}
	if (input.keyState.isPressed(controls.moveBackKey))
	{
		direction -= forwardFlat;
	}
	if (input.keyState.isPressed(controls.moveRightKey))
	{
		direction += right;
	}
	if (input.keyState.isPressed(controls.moveLeftKey))
	{
		direction -= right;
	}
	if (input.keyState.isPressed(controls.moveUpKey))
	{
		direction += WORLD_UP;
	}
	if (input.keyState.isPressed(controls.moveDownKey))
	{
		direction -= WORLD_UP;
	}

	glm::dvec3 position = current.position();

	// glm::normalize() of a zero vector is NaN,
	// so only move when a direction is not a zero vector.
	if (glm::dot(direction, direction) > 0.0)
	{
		position += glm::normalize(direction) * (input.dtSec * controls.moveSpeed);
	}

	return LocalTransform{ glm::dmat4{
		glm::dvec4{ right, 0.0 },
		glm::dvec4{ up, 0.0 },
		glm::dvec4{ -forward, 0.0 },
		glm::dvec4{ position, 1.0 }
	} };
}

} // namespace engine