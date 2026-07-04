#pragma once

#include "platform/InputCodes.hpp"

namespace engine
{

struct Transform;
struct CameraControllerInput;

struct FlyCameraControllerControls
{
	platform::Key moveForwardKey = platform::Key::W;
	platform::Key moveBackKey = platform::Key::S;
	platform::Key moveLeftKey = platform::Key::A;
	platform::Key moveRightKey = platform::Key::D;
	platform::Key moveUpKey = platform::Key::Space;
	platform::Key moveDownKey = platform::Key::LeftShift;

	platform::MouseButton lookButton = platform::MouseButton::Right;
};

struct FlyCameraController
{
	float movementSpeed = 1.0f;
	float mouseSensitivity = 0.1f;

	FlyCameraControllerControls controls{};

	float yawDeg = 0.0f;
	float pitchDeg = 0.0f;

	// TODO: smooth (lerp) movement.

	Transform update(const Transform& current,
		const CameraControllerInput& input);
};

} // namespace engine