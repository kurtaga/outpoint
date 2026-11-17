#pragma once

#include <optional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "math/Ellipsoid.hpp"
#include "platform/InputCodes.hpp"

namespace engine
{

struct LocalTransform;
struct CameraControllerInput;

struct GlobeCameraControllerControls
{
	platform::MouseButton panButton = platform::MouseButton::Left;
	platform::MouseButton orbitButton = platform::MouseButton::Right;

	float zoomSensitivity = 0.12f;
	// How fast the zoom catches up with the scroll input, in 1/s.
	// The time constant is 1 / zoomSmoothing (15 = ~67 ms).
	float zoomSmoothing = 15.0f;
	float orbitSensitivity = 0.015f;
	// Same as zoomSmoothing (12 = ~83 ms). Lower glides longer after release,
	// but also lags more behind the mouse while dragging.
	float orbitSmoothing = 12.0f;
	float panSensitivity = 1.0f;
	// Same as zoomSmoothing (12 = ~83 ms).
	float panSmoothing = 5.0f;

	// Closest the camera may get to the surface, in metres.
};

// Camera pose looking at `target` from `range` metres away, oriented in the
// local East-North-Up frame there: `headingRad` is clockwise from north,
// `elevationRad` is above the local horizon (pi/2 looks straight down).
// Pure — write the result with registry.replace<LocalTransform> to move a
// camera from code.
[[nodiscard]] LocalTransform globe_look_at(const math::Ellipsoid& ellipsoid,
	const glm::dvec3& target, double range, double headingRad,
	double elevationRad);

// TODO: separate state (component) from
// the update function (its a system) or make it static?
struct GlobeCameraController
{
	math::Ellipsoid ellipsoid = math::Ellipsoid::WGS84;

	// TEMP: content sits this far above the ellipsoid at the test site. Picking
	// a smooth surface that far below what is drawn throws pan, orbit and zoom
	// off by the same amount. Replace with a pick against tile bounds.
	double terrainHeight = 350.0;

	GlobeCameraControllerControls controls{};

	std::optional<glm::dvec3> pivot = std::nullopt;
	// Pan rotation (about the globe centre) still to be applied.
	glm::dquat panRemaining{ 1.0, 0.0, 0.0, 0.0 };

	std::optional<glm::dvec3> zoomPivot = std::nullopt;
	// Zoom still to be applied, as log(distance) change. Scroll adds to it,
	// every frame a time based fraction of it is applied.
	double zoomRemaining = 0.0;

	// Separate from the pan pivot, the orbit keeps settling after release.
	std::optional<glm::dvec3> orbitPivot = std::nullopt;
	// Orbit angles still to be applied, in radians.
	double yawRemaining = 0.0;
	double pitchRemaining = 0.0;

	// Point on the globe's surface the camera orbits and pans across. Panning
	// rotates it about the globe centre, so a target at the centre never moves.
	// glm::dvec3 target { 0.0, 0.0, 1.0 };
	// double distance = 5.0;
	// float yawDeg = 0.0f; // around local-up
	// float pitchDeg = 0.0f;

	// TODO: smooth (lerp) movement.

	LocalTransform update(const LocalTransform& localTransform,
		const CameraControllerInput& input);
};

} // namespace engine