#pragma once

#include "platform/InputCodes.hpp"

namespace engine
{

struct LocalTransform;
struct CameraControllerInput;

struct FlyCameraControllerControls
{
	platform::Key moveForwardKey = platform::Key::W;
	platform::Key moveBackKey = platform::Key::S;
	platform::Key moveLeftKey = platform::Key::A;
	platform::Key moveRightKey = platform::Key::D;
	platform::Key moveUpKey = platform::Key::Space;
	platform::Key moveDownKey = platform::Key::LeftShift;

	platform::MouseButton lookButton = platform::MouseButton::Left;

	float moveSpeed = 5.0f;
	float lookSensitivity = 0.1f;
};

struct FlyCameraController
{
	FlyCameraControllerControls controls{};

	float yawDeg = 0.0f;
	float pitchDeg = 0.0f;

	// TODO: smooth (lerp) movement.

	LocalTransform update(
		const LocalTransform& current, const CameraControllerInput& input);
};

} // namespace engine
