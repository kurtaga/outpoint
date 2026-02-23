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
	double distance = 10.0;
	double yaw = 0.0;
	double pitch = 0.0;
};

namespace // anonymous
{

glm::dmat4 to_matrix(const OrbitCameraControl& control)
{
	// Forward direction (camera to target).
	glm::dvec3 forward{
		std::cos(control.pitch) * std::sin(control.yaw),
		-std::sin(control.pitch),
		std::cos(control.pitch) * std::cos(control.yaw)
	};

	// Camera position.
	glm::dvec3 position = control.target - forward * control.distance;

	// Basis vectors.
	glm::dvec3 right = glm::normalize(glm::cross(forward, glm::dvec3(0, 1, 0)));
	glm::dvec3 up = glm::cross(right, forward);

	// Transform matrix (columns).
	glm::dmat4 matrix;
	matrix[0] = glm::dvec4(right, 0.0);
	matrix[1] = glm::dvec4(up, 0.0);
	matrix[2] = glm::dvec4(-forward, 0.0);  // camera looks down -Z
	matrix[3] = glm::dvec4(position, 1.0);

	return matrix;
}

void update_orbit_camera_control(World& main)
{
	auto& keyButtonState = main.registry().ctx().get<KeyButtonState>();
	auto& mouseButtonState = main.registry().ctx().get<MouseButtonState>();
	auto& mouseMotion = main.registry().ctx().get<MouseMotion>();
	auto& mouseScroll = main.registry().ctx().get<MouseScroll>();

	bool leftHeld = mouseButtonState.isPressed(platform::MouseButton::Left);
	bool middleHeld = mouseButtonState.isPressed(platform::MouseButton::Middle);

	const auto& view = main.registry().view<Camera, OrbitCameraControl,
		Relation<RendersTo>>();
	for (auto [mainEntity, camera, orbitControl, rendersTo] : view.each())
	{
		auto& window = main.registry().get<Window>(rendersTo.target);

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

			glm::dvec3 forward{
				std::cos(orbitControl.pitch) * std::sin(orbitControl.yaw),
				-std::sin(orbitControl.pitch),
				std::cos(orbitControl.pitch) * std::cos(orbitControl.yaw)
			};
			glm::dvec3 right = glm::normalize(
				glm::cross(forward, glm::dvec3(0, 1, 0)));
			glm::dvec3 up = glm::cross(right, forward);

			orbitControl.target -= right * mouseMotion.deltaX * panScale;
			orbitControl.target += up * mouseMotion.deltaY * panScale;
		}

		// Zoom: scroll wheel.
		if (mouseScroll.deltaY != 0.0)
		{
			orbitControl.distance *= std::pow(1.1, -mouseScroll.deltaY);
			orbitControl.distance = glm::clamp(orbitControl.distance,
				0.1, 10000.0);
		}

		main.registry().patch<Transform>(mainEntity, [&](Transform& t)
			{
				t.matrix = to_matrix(orbitControl);
			});
	}
}

} // anonymous namespace

struct OrbitCameraControlPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<TimePlugin>() &&
			"OrbitCameraPlugin requires WindowPlugin");

		OP_CHECK(engine.hasPlugin<InputPlugin>() &&
			"OrbitCameraPlugin requires InputPlugin");
			
		OP_CHECK(engine.hasPlugin<CameraPlugin>() &&
			"OrbitCameraPlugin requires CameraPlugin");
	}

	void build(Engine& engine)
	{
		engine.scheduler().addSystem<Stage::Update>([&engine]()
			{
				update_orbit_camera_control(engine.main());
			});

	}
};

}