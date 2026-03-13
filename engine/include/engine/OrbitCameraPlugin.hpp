#pragma once

#include <glm/glm.hpp>

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"

namespace engine
{

struct OrbitCameraControl
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		if (!registry.all_of<Transform>(entity))
		{
			registry.emplace<Transform>(entity);
		}
	}

	glm::dvec3 target{ 0.0 };
	glm::dvec3 up{ 0.0, 1.0, 0.0 };
	double distance = 10.0;
	double yaw = 0.0;
	double pitch = 0.0;
};

namespace // anonymous
{

glm::dmat4 to_matrix(const OrbitCameraControl& control)
{
	// Build a local basis from the surface up direction.
	glm::dvec3 localUp = control.up;

	// Pick an arbitrary right seed that isn't parallel to up.
	glm::dvec3 seed = (std::abs(glm::dot(localUp, glm::dvec3(0, 0, 1))) < 0.99)
		? glm::dvec3(0, 0, 1) : glm::dvec3(1, 0, 0);
	glm::dvec3 localRight = glm::normalize(glm::cross(localUp, seed));
	glm::dvec3 localForward = glm::cross(localRight, localUp);

	// Apply yaw (around local up) then pitch (around local right).
	// Rotation: start looking along localForward, rotate by yaw and pitch.
	glm::dvec3 dir = localForward * std::cos(control.pitch) * std::cos(control.yaw)
		+ localRight * std::cos(control.pitch) * std::sin(control.yaw)
		+ localUp * std::sin(control.pitch);

	// Camera position.
	glm::dvec3 position = control.target - dir * control.distance;

	// Camera basis.
	glm::dvec3 forward = glm::normalize(dir);
	glm::dvec3 right = glm::normalize(glm::cross(forward, localUp));
	glm::dvec3 up = glm::cross(right, forward);

	// Transform matrix (columns).
	glm::dmat4 matrix;
	matrix[0] = glm::dvec4(right, 0.0);
	matrix[1] = glm::dvec4(up, 0.0);
	matrix[2] = glm::dvec4(-forward, 0.0);  // camera looks down -Z
	matrix[3] = glm::dvec4(position, 1.0);

	return matrix;
}

void update_orbit_camera_control(entt::registry& registry,
	KeyState& keyButtonState, MouseButtonState& mouseButtonState,
	MouseMotion& mouseMotion, MouseScroll& mouseScroll)
{
	bool leftHeld = mouseButtonState.isPressed(platform::MouseButton::Left);
	bool middleHeld = mouseButtonState.isPressed(platform::MouseButton::Middle);

	const auto& view = registry.view<Camera, OrbitCameraControl,
		Relation<RendersTo>>();
	for (auto [mainEntity, camera, orbitControl, rendersTo] : view.each())
	{
		auto& window = registry.get<Window>(rendersTo.target);

		if (!window.hovered)
		{
			continue;
		}

		// Orbit: left mouse drag.
		if (leftHeld)
		{
			orbitControl.yaw -= mouseMotion.deltaX * 0.005;
			orbitControl.pitch -= mouseMotion.deltaY * 0.005;
			orbitControl.pitch = glm::clamp(orbitControl.pitch,
				-glm::radians(89.0), glm::radians(89.0));
		}

		// Pan: middle mouse drag.
		if (middleHeld)
		{
			double panScale = orbitControl.distance * 0.002;

			glm::dvec3 localUp = orbitControl.up;
			glm::dvec3 seed = (std::abs(glm::dot(localUp, glm::dvec3(0, 0, 1))) < 0.99)
				? glm::dvec3(0, 0, 1) : glm::dvec3(1, 0, 0);
			glm::dvec3 localRight = glm::normalize(glm::cross(localUp, seed));
			glm::dvec3 localForward = glm::cross(localRight, localUp);

			glm::dvec3 dir = localForward * std::cos(orbitControl.pitch) * std::cos(orbitControl.yaw)
				+ localRight * std::cos(orbitControl.pitch) * std::sin(orbitControl.yaw)
				+ localUp * std::sin(orbitControl.pitch);

			glm::dvec3 forward = glm::normalize(dir);
			glm::dvec3 right = glm::normalize(glm::cross(forward, localUp));
			glm::dvec3 up = glm::cross(right, forward);

			orbitControl.target -= right * mouseMotion.deltaX * panScale;
			orbitControl.target += up * mouseMotion.deltaY * panScale;
		}

		// Zoom: scroll wheel.
		if (mouseScroll.deltaY != 0.0)
		{
			orbitControl.distance *= std::pow(1.1, -mouseScroll.deltaY);
			orbitControl.distance = glm::clamp(orbitControl.distance,
				0.1, 1000000.0);
		}

		registry.patch<Transform>(mainEntity, [&](Transform& t)
			{
				t.matrix = to_matrix(orbitControl);
			});
	}

	if (keyButtonState.isJustPressed(platform::Key::P))
	{
		auto view = registry.view<OrbitCameraControl>();
		for (auto [e, o] : view.each())
		{
			OP_LOG_INFO("orbit: distance={:.2f} yaw={:.4f} pitch={:.4f} "
				"target=({:.2f}, {:.2f}, {:.2f})",
				o.distance, o.yaw, o.pitch,
				o.target.x, o.target.y, o.target.z);
		}
	}
}

} // anonymous namespace

struct OrbitCameraControlPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<TimePlugin>() &&
			"OrbitCameraControlPlugin requires TimePlugin");

		OP_CHECK(engine.hasPlugin<InputPlugin>() &&
			"OrbitCameraPlugin requires InputPlugin");
			
		OP_CHECK(engine.hasPlugin<CameraPlugin>() &&
			"OrbitCameraPlugin requires CameraPlugin");
	}

	void build(Engine& engine)
	{
		engine.addSystem<Main, Update, &update_orbit_camera_control>();
	}
};

}