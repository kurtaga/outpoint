#pragma once

#include "platform/InputCodes.hpp"

namespace engine
{

struct Transform;
struct CameraControllerInput;

struct FlyCameraControllerControls
{
	platform::Key moveForward = platform::Key::W;
	platform::Key moveBack = platform::Key::S;
	platform::Key moveLeft = platform::Key::A;
	platform::Key moveRight = platform::Key::D;
	platform::Key moveUp = platform::Key::Space;
	platform::Key moveDown = platform::Key::LeftShift;

	platform::MouseButton look = platform::MouseButton::Right;
};

struct FlyCameraController
{
	float movementSpeed = 1.0f;
	float mouseSensitivity = 0.1f;

	FlyCameraControllerControls controls{};

	float yawDeg = 0.0f;
	float pitchDeg = 0.0f;

	Transform update(const Transform& current,
		const CameraControllerInput& input);
};

} // namespace engine