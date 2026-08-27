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

	platform::MouseButton lookButton = platform::MouseButton::Right;

	float moveSpeed = .50f;
	float lookSensitivity = 0.1f;
};

// TODO: currently not meant for movement on the globe.
// This could be a setting or a knob.
struct FlyCameraController
{
	FlyCameraControllerControls controls{};

	float yawDeg = 0.0f;
	float pitchDeg = 0.0f;

	// TODO: smooth (lerp) movement.

	LocalTransform update(const LocalTransform& current,
		const CameraControllerInput& input);
};

} // namespace engine