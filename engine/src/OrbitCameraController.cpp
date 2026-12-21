#include "engine/OrbitCameraController.hpp"

#include "engine/CameraControllerPlugin.hpp"
#include "engine/TransformPlugin.hpp"

namespace engine
{

LocalTransform OrbitCameraController::update(
	const LocalTransform& current, const CameraControllerInput& input)
{
	// Handle dolly.
	// As we scroll mouse wheel forward (deltaY > 0)
	// we want to get closer to the pivot, thus reducing the distance.
	distance *= std::pow(controls.dollyFactor, input.mouseScroll.deltaY);
	distance = std::clamp(distance, controls.minDistance, controls.maxDistance);

	// NOTE: mouse motion is one of the few inputs that should not
	// be multiplied by delta time, as we already receive the full accumulated
	// movement since the last frame.

	// Handle orbiting.
	if (input.mouseButtonState.isPressed(controls.orbitButton))
	{
		yawDeg -= static_cast<float>(
			input.mouseMotion.deltaX * controls.orbitSensitivity);
		pitchDeg += static_cast<float>(
			input.mouseMotion.deltaY * controls.orbitSensitivity);

		pitchDeg = std::clamp(pitchDeg, -90.0f, 90.0f);
	}

	float yawRad = glm::radians(yawDeg);
	float pitchRad = glm::radians(pitchDeg);

	// "Dir" stands for direction, meaning a normalized vector.
	const glm::dvec3 pivotToEyeDir = glm::vec3{
		std::cos(pitchRad) * std::cos(yawRad),
		std::cos(pitchRad) * std::sin(yawRad),
		std::sin(pitchRad),
	};
	const glm::dvec3 forwardDir = -pivotToEyeDir;
	const glm::dvec3 rightDir{-std::sin(yawRad), std::cos(yawRad), 0.0};
	const glm::dvec3 upDir =
		glm::cross(rightDir, forwardDir); // already normalized

	// Handle panning.
	if (input.mouseButtonState.isPressed(controls.panButton))
	{
		const double visibleWorldHeightAtDistance =
			2.0 * distance * std::tan(input.verticalFov / 2.0);
		const double worldDistancePerPixel =
			visibleWorldHeightAtDistance / input.pixelViewport.height;

		pivot += (-input.mouseMotion.deltaX * rightDir +
					 input.mouseMotion.deltaY * upDir) *
			worldDistancePerPixel;
	}

	// Return the updated (new) transform.
	return LocalTransform{
		.localToParent =
			glm::dmat4{
				glm::dvec4{rightDir, 0},
				glm::dvec4{upDir, 0},
				glm::dvec4{-forwardDir, 0}, // camera looks at -z
				glm::dvec4{pivot + distance * pivotToEyeDir, 1.0},
			},
	};
}

} // namespace engine
