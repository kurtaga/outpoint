#include "engine/GlobeCameraController.hpp"

#include <cmath>
#include <optional>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "math/Ellipsoid.hpp"
#include "math/Ray.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/CameraControllerPlugin.hpp"
#include "engine/PickingPlugin.hpp"

namespace engine
{

namespace // anonymous
{

const math::Ellipsoid WGS84_ELLIPSOID{ 1.0, 1.0, 1.0 };

glm::dvec3 ndc_to_view(const glm::dvec3& ndc, const glm::dmat4& clipToView)
{
	const glm::dvec4 view = clipToView * glm::dvec4(ndc, 1.0);

	return glm::dvec3(view) / view.w; // homogeneous divide!
}

math::Ray pixel_to_view_ray(glm::vec2 pixel,
	const math::Rectangle<std::uint32_t> viewport, const glm::mat4 viewToClip)
{
	const glm::dmat4 clipToView = glm::inverse(glm::dmat4(viewToClip));

	const glm::vec2 normalizedPixel{
		(pixel.x - static_cast<float>(viewport.x)) /
			static_cast<float>(viewport.width),
		(pixel.y - static_cast<float>(viewport.y)) /
			static_cast<float>(viewport.height),
	};

	// NDC range is always [-1, 1] for x and y coordinates.
	const glm::dvec2 ndc2d{ 2.0 * normalizedPixel.x - 1.0,
		1.0 - 2.0 * normalizedPixel.y };

	// Two points on the ray.
	// NOTE: accounting for reverse-Z.
	// 0.5 is just some finite depth past the near plane, which is at 1.
	// (avoid the far plane, depth 0, due to division in ndc_to_view).
	const glm::dvec3 nearPoint =
	 	ndc_to_view(glm::dvec3{ ndc2d, 1.0 }, clipToView);
	// const glm::dvec3 midPoint =
	// 	ndc_to_view(glm::dvec3 { ndc2d, 0.5 }, clipToView);
	//
	// return math::Ray{ nearPoint, glm::normalize(midPoint - nearPoint) };

	// We can just do this?
	return math::Ray{ .origin = nearPoint,
		.direction = glm::normalize(nearPoint) };
}

} // anonymous namespace

LocalTransform globe_look_at(const math::Ellipsoid& ellipsoid,
	const glm::dvec3& target, double range, double headingRad,
	double elevationRad)
{
	const glm::dvec3 up = ellipsoid.normalAt(target);

	// East-North-Up basis at the target. The reference axis has to be away
	// from up or the cross product degenerates, so swap it near the poles.
	const glm::dvec3 reference = std::abs(up.z) < 0.9
		? glm::dvec3{ 0.0, 0.0, 1.0 }
		: glm::dvec3{ 1.0, 0.0, 0.0 };
	const glm::dvec3 east = glm::normalize(glm::cross(reference, up));
	const glm::dvec3 north = glm::cross(up, east);

	const glm::dvec3 direction =
		east * (std::cos(elevationRad) * std::sin(headingRad)) +
		north * (std::cos(elevationRad) * std::cos(headingRad)) +
		up * std::sin(elevationRad);

	const glm::dvec3 position = target + direction * range;

	const glm::dvec3 forward = glm::normalize(target - position);

	// Looking straight down makes forward parallel to up, which collapses the
	// basis. North is the conventional screen-up for a nadir view.
	const glm::dvec3 upHint =
		std::abs(glm::dot(forward, up)) > 0.999 ? north : up;

	const glm::dvec3 right = glm::normalize(glm::cross(forward, upHint));
	const glm::dvec3 cameraUp = glm::cross(right, forward);

	glm::dmat4 localToParent{ 1.0 };
	localToParent[0] = glm::dvec4(right, 0.0);
	localToParent[1] = glm::dvec4(cameraUp, 0.0);
	localToParent[2] = glm::dvec4(-forward, 0.0);
	localToParent[3] = glm::dvec4(position, 1.0);

	return LocalTransform{ localToParent };
}

LocalTransform GlobeCameraController::update(
	const LocalTransform& localTransform,
	const CameraControllerInput& input)
{
	LocalTransform transform = localTransform;

	// TODO: an empty pick stops zoom, pan and orbit alike. Only pan and orbit
	// actually need a target; zoom could fall back to the view direction.
	if (input.pickHits.empty())
	{
		return transform;
	}

	// const glm::dvec3 target = input.pickHits.front().point;
	const glm::dvec3 target = input.pickHits.back().point;

	// Zoom.
	if (input.mouseScroll.deltaY != 0.0)
	{
		const glm::dvec3 position = localTransform.position();

		// Already distance proportional.
		glm::dvec3 step = (target - position) *
			(input.mouseScroll.deltaY * controls.zoomSensitivity);

		// Shorten the step to land on a shell above the surface rather than
		// rejecting it, so zoom stays smooth right up to the limit. Zooming
		// out points away from the globe and simply misses the shell.
		const double stepLength = glm::length(step);
		if (stepLength > 0.0)
		{
			const math::Ellipsoid shell{
				ellipsoid.semiAxes };
			const math::Ray zoomRay{ .origin = position,
				.direction = step / stepLength };

			const std::optional<double> limit = shell.intersect(zoomRay);
			if (limit.has_value() && *limit < stepLength)
			{
				step = zoomRay.direction * *limit;
			}
		}

		transform.localToParent[3] = glm::dvec4(position + step, 1.0);
	}

	// Pan.
	if (input.mouseButtonState.isJustPressed(controls.panButton))
	{
		pivot = target;
	} else if (input.mouseButtonState.isPressed(controls.panButton) &&
		pivot && input.pickRay)
	{
		// Drag against a sphere through the grabbed point rather than the hit
		// list. Bounds hits jump at tile boundaries because they are box
		// entries rather than a surface; a sphere is smooth, sits at the right
		// height, and rotation about the globe centre maps it exactly onto
		// itself so there is no flattening error either.
		const double radius = glm::length(*pivot);
		const math::Ellipsoid grabSurface{ radius, radius, radius };

		const std::optional<double> t = grabSurface.intersect(*input.pickRay);
		if (t.has_value())
		{
			const glm::dvec3 dragged = input.pickRay->pointAt(*t);

			const glm::dquat rotation = glm::rotation(
				glm::normalize(dragged), glm::normalize(*pivot));

			transform.localToParent =
				glm::dmat4(rotation) * transform.localToParent;
		}
	}

	// Orbit.
	if (input.mouseButtonState.isJustPressed(controls.orbitButton))
	{
		pivot = target;
	} else if (input.mouseButtonState.isPressed(controls.orbitButton))
	{
		const glm::dvec3 up = ellipsoid.normalAt(*pivot);
		const glm::dvec3 right = glm::dvec3(transform.localToParent[0]);

		const glm::dmat4 yaw = glm::rotate(glm::dmat4{ 1.0 },
			-input.mouseMotion.deltaX * controls.orbitSensitivity, up);
		const glm::dmat4 pitch = glm::rotate(glm::dmat4{ 1.0 },
			-input.mouseMotion.deltaY * controls.orbitSensitivity, right);

		transform.localToParent =
			glm::translate(glm::dmat4{ 1.0 }, *pivot) * (yaw * pitch) *
			glm::translate(glm::dmat4{ 1.0 }, -*pivot) *
			transform.localToParent;

	}

	return transform;


	// const glm::dvec3 eye = localTransform.position();
	// eye -= input.mouseScroll.deltaY * controls.zoomSensitivity;
	//
	// if (input.mouseButtonState.isPressed(controls.orbitButton))
	// {
	// 	yawDeg += input.mouseMotion.deltaX * controls.orbitSensitivity;
	// 	pitchDeg += input.mouseMotion.deltaY * controls.orbitSensitivity;
	// }
	//
	// if (input.mouseButtonState.isPressed(controls.panButton))
	// {
	//
	// }
	//
	// const double yawRad = glm::radians(static_cast<double>(yawDeg));
	// const double pitchRad = glm::radians(static_cast<double>(pitchDeg));
	//
	// // Direction from target to eye.
	// const glm::dvec3 offset{
	// 	std::cos(yawRad) * std::cos(pitchRad),
	// 	std::sin(pitchRad),
	// 	std::sin(yawRad) * std::cos(pitchRad),
	// };
	//
	// static constexpr glm::dvec3 worldUp{ 0.0, 1.0, 0.0 };
	// const glm::dvec3 forward = -offset;
	// const glm::dvec3 right = glm::normalize(glm::cross(forward, worldUp));
	// const glm::dvec3 cameraUp = glm::cross(right, forward);

	// if (input.mouseButtonState.isPressed(controls.panButton))
	// {
	// 	// Rotating about the globe centre keeps the target on the surface
	// 	// without re-projecting it. Scaled by distance because the closer in,
	// 	// the less surface a pixel of drag covers.
	// 	const double radiansPerPixel = controls.panSensitivity * distance /
	// 		static_cast<double>(input.pixelViewport.height);
	//
	// 	const double aroundUp = -input.mouseMotion.deltaX * radiansPerPixel;
	// 	const double aroundRight = -input.mouseMotion.deltaY * radiansPerPixel;
	//
	// 	target = glm::dvec3(
	// 		glm::rotate(glm::dmat4{ 1.0 }, aroundUp, cameraUp) *
	// 		glm::dvec4(target, 1.0));
	// 	target = glm::dvec3(
	// 		glm::rotate(glm::dmat4{ 1.0 }, aroundRight, right) *
	// 		glm::dvec4(target, 1.0));
	// }

	// LocalTransform transform;
	// // NOTE: glm::lookAt creates the view matrix (does inverse inside).
	// // We later in ViewPlugin also do this inverse of localToParent
	// // to get view matrix. Basically undo that inverse.
	// transform.localToParent = glm::inverse(
	// 	glm::lookAt(target + offset * distance, target, worldUp));
	//
	// return transform;
}

} // namespace engine