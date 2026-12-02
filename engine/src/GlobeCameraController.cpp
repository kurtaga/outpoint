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
#include "engine/ViewPlugin.hpp"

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

	// The nearest hit (they're sorted by distance): the depth drawn under the
	// mouse, else the globe below it.
	const PickHit* pickHit =  input.pickHits.empty() ? nullptr :
		&input.pickHits.front();
		// picking::first<PickDepthHitData>(input.pickHits);

	// Zoom.
	// TODO: could fall back to the view direction rather than needing a hit.
	if (pickHit && input.mouseScroll.deltaY != 0.0)
	{
		// Latch the point under the cursor, the zoom keeps heading to it
		// while it settles.
		zoomPivot = pickHit->position;
		zoomRemaining -= input.mouseScroll.deltaY * controls.zoomSensitivity;
	}

	if (zoomPivot && zoomRemaining != 0.0)
	{
		// Exponential smoothing, time based so it is frame rate independent.
		// In log(distance), so it feels the same at any distance, and the
		// steps add up to exactly the scrolled amount.
		const double step = zoomRemaining *
			(1.0 - std::exp(-input.dtSec * controls.zoomSmoothing));
		zoomRemaining -= step;

		const glm::dvec3 cameraPosition = localTransform.position();

		const glm::dvec3 toTarget = *zoomPivot - cameraPosition;
		const double distanceToTarget = glm::length(toTarget);

		const double limit = glm::min(distanceToTarget,
			// FIXME: near plane is directly forward, while target can
			// be diagonal. Meaning the zoom needs to be stopped earlier
			// for it not to be culled by near plane.
			// That is why for now we just scale it by a factor of 2.0.
			2.0 * static_cast<double>(input.nearPlane));

		double newDistance = distanceToTarget * std::exp(step);
		if (newDistance <= limit)
		{
			newDistance = limit;
			zoomRemaining = 0.0; // hit the limit, drop the rest
		}

		// Settled, small enough to not be visible anymore.
		if (std::abs(zoomRemaining) < 1e-4)
		{
			zoomRemaining = 0.0;
		}

		const glm::dvec3 zoomDirection = toTarget / distanceToTarget;

		const glm::dvec3 newCameraPosition =
			*zoomPivot - zoomDirection * newDistance;

		transform.localToParent[3] = glm::dvec4(newCameraPosition, 1.0);
	}

	// Pan.
	if (input.mouseButtonState.isJustPressed(controls.panButton))
	{
		pivot = pickHit ? std::optional{ pickHit->position } : std::nullopt;
		panRemaining = glm::dquat{ 1.0, 0.0, 0.0, 0.0 };
	} else if (input.mouseButtonState.isPressed(controls.panButton) &&
		pivot && input.pickRay)
	{
		const double radius = glm::length(*pivot);
		const math::Ellipsoid globeSphere{ radius, radius, radius };

		const std::optional<double> t = globeSphere.intersect(*input.pickRay);
		if (t.has_value())
		{
			const glm::dvec3 dragged = input.pickRay->pointAt(*t);

			// Replaced, not accumulated: the ray comes from the current
			// (lagging) camera, so this already is the whole rotation still
			// needed to bring the pivot under the cursor.
			panRemaining = glm::rotation(
				glm::normalize(dragged), glm::normalize(*pivot));
		}
	}

	if (glm::angle(panRemaining) > 1e-9)
	{
		// Same exponential smoothing as the zoom, as a slerp from identity.
		const double k = 1.0 - std::exp(-input.dtSec * controls.panSmoothing);
		const glm::dquat step =
			glm::slerp(glm::dquat{ 1.0, 0.0, 0.0, 0.0 }, panRemaining, k);
		panRemaining = glm::inverse(step) * panRemaining;

		transform.localToParent = glm::dmat4(step) * transform.localToParent;
	} else
	{
		panRemaining = glm::dquat{ 1.0, 0.0, 0.0, 0.0 };
	}

	// Orbit.
	if (input.mouseButtonState.isJustPressed(controls.orbitButton))
	{
		orbitPivot =
			pickHit ? std::optional{ pickHit->position } : std::nullopt;
		yawRemaining = 0.0;
		pitchRemaining = 0.0;
	} else if (input.mouseButtonState.isPressed(controls.orbitButton) &&
		orbitPivot)
	{
		yawRemaining -= input.mouseMotion.deltaX * controls.orbitSensitivity;
		pitchRemaining -= input.mouseMotion.deltaY * controls.orbitSensitivity;
	}

	if (orbitPivot && (yawRemaining != 0.0 || pitchRemaining != 0.0))
	{
		// Same exponential smoothing as the zoom.
		const double k =
			1.0 - std::exp(-input.dtSec * controls.orbitSmoothing);
		const double yawStep = yawRemaining * k;
		const double pitchStep = pitchRemaining * k;
		yawRemaining -= yawStep;
		pitchRemaining -= pitchStep;

		// Settled, small enough to not be visible anymore.
		if (std::abs(yawRemaining) < 1e-6 && std::abs(pitchRemaining) < 1e-6)
		{
			yawRemaining = 0.0;
			pitchRemaining = 0.0;
		}

		const glm::dvec3 up = ellipsoid.normalAt(*orbitPivot);
		const glm::dvec3 right = glm::dvec3(transform.localToParent[0]);

		const glm::dmat4 yaw = glm::rotate(glm::dmat4{ 1.0 }, yawStep, up);
		const glm::dmat4 pitch =
			glm::rotate(glm::dmat4{ 1.0 }, pitchStep, right);

		transform.localToParent =
			glm::translate(glm::dmat4{ 1.0 }, *orbitPivot) * (yaw * pitch) *
			glm::translate(glm::dmat4{ 1.0 }, -*orbitPivot) *
			transform.localToParent;
	}

	return transform;
}

} // namespace engine