#include "engine/GlobeCameraController.hpp"

#include <cmath>
#include <optional>

#include <glm/gtc/quaternion.hpp>

#include "math/Ellipsoid.hpp"
#include "math/Ray.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/CameraControllerPlugin.hpp"

namespace engine
{

namespace // anonymous
{

const math::Ellipsoid WGS84_ELLIPSOID{ 6378137.0, 6378137.0, 6356752.314245 };

glm::dvec3 ndc_to_view(const glm::dmat4& clipToView, const glm::dvec3& ndc)
{
	const glm::dvec4 view = clipToView * glm::dvec4(ndc, 1.0);

	// TODO: a bit confused with homogenous divide
	// and the fact this divides makes it
	// a ndc (not a clip) to view transformation.
	return glm::dvec3(view) / view.w; // homogeneous divide!
}

math::Ray make_ray(const math::Rectangle<std::uint32_t>& pixelViewport,
	const glm::mat4& viewToClip, float px, float py)
{
	const glm::dmat4 clipToView = glm::inverse(glm::dmat4(viewToClip));

	const glm::vec2 normalizedPixel{
		(px - static_cast<float>(pixelViewport.x)) /
			static_cast<float>(pixelViewport.width),
		(py - static_cast<float>(pixelViewport.y)) /
			static_cast<float>(pixelViewport.height),
	};

	const glm::dvec2 ndc2d{ 2.0 * normalizedPixel.x - 1.0,
		1.0 - 2.0 * normalizedPixel.y };

	// Two points on the ray.
	// 0.5 is just some finite depth past the near plane
	// (avoid the far plane, depth 0, which is at infinity in reverse-Z).
	const glm::dvec3 nearPoint =
		ndc_to_view(clipToView, glm::dvec3{ ndc2d, 1.0 });
	const glm::dvec3 midPoint =
		ndc_to_view(clipToView, glm::dvec3 { ndc2d, 0.5 });

	return math::Ray{ nearPoint, glm::normalize(midPoint - nearPoint) };
}

} // anonymous namespace

// FIXME: this controller thinks in world space, yet it
// reads and writes localToParent. That only holds while
// the camera is parentless (then localToParent == localToWorld).
LocalTransform GlobeCameraController::update(
	const LocalTransform& localTransform,
	const CameraControllerInput& input)
{
	// If target is at ellipsoid's center, math::Ellipsoid::normalAt's
	// glm::normalize will return NaN (poisoning the whole camera basis, which
	// later trips cesium's "normal must be normalized"). Skip until a real
	// target is set (e.g. by frame_camera_on_tileset once the tileset loads).
	if (distance <= 0.0 || target == glm::dvec3{ 0.0 })
	{
		return localTransform;
	}

	// Pan.
	// Rotate the target so the point under the cursor
	// stays under the cursor.
	if (input.mouseButtonState.isPressed(controls.panButton))
	{
		const float currentX = static_cast<float>(input.mouseMotion.x);
		const float currentY = static_cast<float>(input.mouseMotion.y);
		const float previousX =
			currentX - static_cast<float>(input.mouseMotion.deltaX);
		const float previousY =
			currentY - static_cast<float>(input.mouseMotion.deltaY);

		const math::Ray currentRay = make_ray(input.pixelViewport,
			input.viewToClip, currentX, currentY)
				.transform(localTransform.localToParent);
		const math::Ray previousRay = make_ray(input.pixelViewport,
			input.viewToClip, previousX, previousY)
				.transform(localTransform.localToParent);

		// TODO: once GPU picking is implemented,
		// possibly pick the actual rendered surface (depth buffer)
		// under the cursor instead of this analytic ellipsoid.
		const double targetScale =
			glm::length(target / WGS84_ELLIPSOID.semiAxes);
		const math::Ellipsoid pickEllipsoid{
			WGS84_ELLIPSOID.semiAxes * targetScale };

		const std::optional<double> currentT =
			pickEllipsoid.intersect(currentRay);
		const std::optional<double> previousT =
			pickEllipsoid.intersect(previousRay);

		// Skip if either ray missed the globe.
		if (currentT && previousT)
		{
			const glm::dvec3 from =
				glm::normalize(currentRay.origin +
					currentRay.direction * *currentT);
			const glm::dvec3 to =
				glm::normalize(previousRay.origin +
					previousRay.direction * *previousT);

			// const glm::dvec3 rotationAxis = glm::cross(from, to);
			// // Length of cross product is sinus angle,
			// // this is its mathematical property.
			// const double sinAngle = glm::length(rotationAxis);
			// if (sinAngle > 1e-12)
			// {
			// 	const double angle = std::atan2(sinAngle, glm::dot(from, to));
			// 	target = glm::angleAxis(angle, rotationAxis / sinAngle) * target;
			// }

			// TODO: don't understand the math behind this,
			// which achieves the same as commented out code above.
			// It has something to do with quaternions I believe.
			const glm::dquat swing = glm::normalize(
				glm::dquat(1.0 + glm::dot(from, to), glm::cross(from, to)));
			target = swing * target;
		}
	}

	// Orbit.
	if (input.mouseButtonState.isPressed(controls.orbitButton))
	{
		yawDeg += static_cast<float>(
			input.mouseMotion.deltaX * controls.orbitSensitivity);

		pitchDeg += static_cast<float>(
			input.mouseMotion.deltaY * controls.orbitSensitivity);
		pitchDeg = glm::clamp(pitchDeg, 1.0f, 90.0f);
	}

	// Zoom.
	// Scroll scales distance exponentially, so it feels constant
	// at any altitude.
	if (input.mouseScroll.deltaY != 0.0)
	{
		distance *= std::exp(
			-input.mouseScroll.deltaY * controls.zoomSensitivity);
		distance = glm::max(distance, 1.0); // never actually reach the target
	}

	// The east north up (ENU) local tangent plane.
	// This is a frame glued to the ellipsoid.
	const glm::dvec3 up = WGS84_ELLIPSOID.normalAt(target);
	const glm::dvec3 east = glm::normalize(
		// TODO: engine is currently Z-up (matches geospatial conventions).
		// Rethink this decision in the future.
		glm::cross(glm::dvec3(0.0, 0.0, 1.0), up));
	const glm::dvec3 north = glm::cross(up, east);

	// Now we need camera's frame.
	const double yawRad = glm::radians(static_cast<double>(yawDeg));
	const double pitchRad = glm::radians(static_cast<double>(pitchDeg));

	// TODO: understand this math better.
	const glm::dvec3 compass =
		north * std::cos(yawRad) + east * std::sin(yawRad);
	const glm::dvec3 offset =
		up * std::sin(pitchRad) - compass * std::cos(pitchRad);
	const glm::dvec3 position = target + offset * distance;

	const glm::dvec3 cameraForward = glm::normalize(target - position);
	// Use compass, not forward.
	// At pitch 90 forward is parallel to up, so cross(forward, up)
	// would be zero. Compass is always perpendicular to up.
	const glm::dvec3 cameraRight = glm::normalize(glm::cross(compass, up));
	const glm::dvec3 cameraUp = glm::cross(cameraRight, cameraForward);

	return LocalTransform{ glm::dmat4{
		glm::dvec4{ cameraRight, 0.0 },
		glm::dvec4{ cameraUp, 0.0 },
		glm::dvec4{ -cameraForward, 0.0 },
		glm::dvec4{ position, 1.0 },
	} };
}

} // namespace engine