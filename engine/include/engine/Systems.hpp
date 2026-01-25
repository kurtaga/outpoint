#pragma once

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ecs/World.hpp"
#include "platform/InputState.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/OrbitCameraController.hpp"

namespace engine::system
{

// Updates OrbitCameraController from input.
// Writes camera position to Transform.
// Rotation is stored in controller (yaw, pitch) and read during view extraction.
inline void orbitCamera(ecs::World& world, const platform::InputState& input, float dt)
{
	const auto& pointer = input.pointer();
	const auto& keyboard = input.keyboard();

	auto view = world.view<Transform, OrbitCameraController>();
	for (auto entity : view)
	{
		auto& transform = view.get<Transform>(entity);
		auto& controller = view.get<OrbitCameraController>(entity);

		// Mouse input
		bool leftDown = pointer.isDown(platform::MouseButton::Left);
		bool rightDown = pointer.isDown(platform::MouseButton::Right);

		if (leftDown || rightDown)
		{
			auto [px, py] = pointer.position();

			if (!controller.dragging)
			{
				controller.dragging = true;
				controller.lastPointerX = px;
				controller.lastPointerY = py;
			}

			float dx = static_cast<float>(px - controller.lastPointerX);
			float dy = static_cast<float>(py - controller.lastPointerY);
			controller.lastPointerX = px;
			controller.lastPointerY = py;

			if (leftDown)
			{
				// Pan: move the target.
				controller.panVelocity.x +=
					-dx * controller.panSensitivity * controller.distance;
				controller.panVelocity.z +=
					dy * controller.panSensitivity * controller.distance;
			}

			if (rightDown)
			{
				// Orbit: rotate around the target.
				controller.orbitVelocity.x += -dx * controller.orbitSensitivity;
				controller.orbitVelocity.y += -dy * controller.orbitSensitivity;
			}
		}
		else
		{
			controller.dragging = false;
		}

		// Scroll zoom
		auto [scrollX, scrollY] = pointer.scrollDelta();
		if (scrollY != 0.0)
		{
			controller.zoomVelocity +=
				static_cast<float>(-scrollY) * controller.zoomSensitivity;
		}

		// Keyboard input
		glm::vec3 keyPan{ 0.0f };
		if (keyboard.isDown(platform::Key::W)) keyPan.z += 1.0f;
		if (keyboard.isDown(platform::Key::S)) keyPan.z -= 1.0f;
		if (keyboard.isDown(platform::Key::A)) keyPan.x -= 1.0f;
		if (keyboard.isDown(platform::Key::D)) keyPan.x += 1.0f;

		if (glm::length(keyPan) > 0.0f)
		{
			keyPan = glm::normalize(keyPan);
			controller.panVelocity += keyPan * controller.panSpeed * controller.distance * dt;
		}

		if (keyboard.isDown(platform::Key::Q)) controller.orbitVelocity.x += controller.orbitSpeed * dt;
		if (keyboard.isDown(platform::Key::E)) controller.orbitVelocity.x -= controller.orbitSpeed * dt;
		if (keyboard.isDown(platform::Key::R)) controller.zoomVelocity -= controller.zoomSpeed * dt;
		if (keyboard.isDown(platform::Key::F)) controller.zoomVelocity += controller.zoomSpeed * dt;

		// Apply velocities.
		controller.yaw += controller.orbitVelocity.x;
		controller.pitch += controller.orbitVelocity.y;
		controller.pitch = std::clamp(controller.pitch, controller.minPitch, controller.maxPitch);

		controller.distance *= (1.0f + controller.zoomVelocity);
		controller.distance = std::clamp(controller.distance, controller.minDistance, controller.maxDistance);

		// Pan in camera-local ground plane
		if (glm::length(controller.panVelocity) > 0.0001f)
		{
			glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0.0f, 1.0f, 0.0f));

			glm::vec3 forward = yawRot * glm::vec3(0.0f, 0.0f, -1.0f);
			glm::vec3 right = yawRot * glm::vec3(1.0f, 0.0f, 0.0f);

			forward.y = 0.0f;
			right.y = 0.0f;

			if (glm::length(forward) > 0.0f) forward = glm::normalize(forward);
			if (glm::length(right) > 0.0f) right = glm::normalize(right);

			controller.target += glm::dvec3(right) * static_cast<double>(controller.panVelocity.x);
			controller.target += glm::dvec3(forward) * static_cast<double>(controller.panVelocity.z);
		}

		// Damping
		float dampFactor = std::exp(-controller.damping * dt);
		controller.panVelocity *= dampFactor;
		controller.orbitVelocity *= dampFactor;
		controller.zoomVelocity *= dampFactor;

		// Compute camera transform from orbit state.
		glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
		glm::quat pitchRot = glm::angleAxis(controller.pitch, glm::vec3(1.0f, 0.0f, 0.0f));
		glm::quat rotation = yawRot * pitchRot;

		glm::dvec3 offset = glm::dvec3(rotation * glm::vec3(0.0f, 0.0f, controller.distance));
		glm::dvec3 position = controller.target + offset;

		// Store full transform (position + rotation) in Transform
		glm::dmat4 rotationMatrix = glm::mat4_cast(rotation);
		transform.matrix.data = glm::translate(glm::dmat4(1.0), position) * rotationMatrix;
	}
}

} // namespace engine::system
