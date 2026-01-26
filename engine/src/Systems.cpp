#include "engine/Systems.hpp"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ecs/World.hpp"
#include "platform/InputState.hpp"
#include "engine/Components.hpp"

namespace engine::system
{

void orbit_camera(ecs::World& world, const platform::InputState& input, float dt)
{
	const auto& pointer = input.pointer();
	const auto& keyboard = input.keyboard();

	auto view = world.view<Transform, OrbitCameraController>();
	for (auto entity : view)
	{
		auto& transform = view.get<Transform>(entity);
		auto& controller = view.get<OrbitCameraController>(entity);

		// Handle mouse input.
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
				// Pan (move target).
				controller.panVelocity.x +=
					-dx * controller.panSensitivity * controller.distance;
				controller.panVelocity.z +=
					dy * controller.panSensitivity * controller.distance;
			}

			if (rightDown)
			{
				// Orbit (rotate around target).
				controller.orbitVelocity.x += -dx * controller.orbitSensitivity;
				controller.orbitVelocity.y += -dy * controller.orbitSensitivity;
			}
		}
		else
		{
			controller.dragging = false;
		}

		// Handle scroll.
		auto [scrollX, scrollY] = pointer.scrollDelta();
		if (scrollY != 0.0)
		{
			controller.zoomVelocity +=
				static_cast<float>(-scrollY) * controller.zoomSensitivity;
		}

		// Handle keyboard input.

		// Pan (move target).
		glm::vec3 keyPan{ 0.0f };
		if (keyboard.isDown(platform::Key::W)) 
		{
			keyPan.z += 1.0f;
		}
		if (keyboard.isDown(platform::Key::S)) 
		{
			keyPan.z -= 1.0f;
		}
		if (keyboard.isDown(platform::Key::A)) 
		{
			keyPan.x -= 1.0f;
		}
		if (keyboard.isDown(platform::Key::D)) 
		{
			keyPan.x += 1.0f;
		}

		if (glm::length(keyPan) > 0.0f)
		{
			keyPan = glm::normalize(keyPan);
			controller.panVelocity += keyPan * controller.panSpeed * controller.distance * dt;
		}

		if (keyboard.isDown(platform::Key::Q))
		{
			controller.orbitVelocity.x += controller.orbitSpeed * dt;
		}
		if (keyboard.isDown(platform::Key::E))
		{
			controller.orbitVelocity.x -= controller.orbitSpeed * dt;
		}
		if (keyboard.isDown(platform::Key::R))
		{
			controller.zoomVelocity -= controller.zoomSpeed * dt;
		}
		if (keyboard.isDown(platform::Key::F))
		{
			controller.zoomVelocity += controller.zoomSpeed * dt;
		}

		// Apply velocities.
		controller.yaw += controller.orbitVelocity.x;
		controller.pitch += controller.orbitVelocity.y;
		controller.pitch = std::clamp(controller.pitch, controller.minPitch,
			controller.maxPitch);

		controller.distance *= (1.0f + controller.zoomVelocity);
		controller.distance = std::clamp(controller.distance,
			controller.minDistance, controller.maxDistance);

		// Pan in camera-local ground plane.
		if (glm::length(controller.panVelocity) > 0.0001f)
		{
			glm::quat yawRot = glm::angleAxis(controller.yaw,
				glm::vec3(0.0f, 1.0f, 0.0f));

			glm::vec3 forward = yawRot * glm::vec3(0.0f, 0.0f, -1.0f);
			glm::vec3 right = yawRot * glm::vec3(1.0f, 0.0f, 0.0f);

			forward.y = 0.0f;
			right.y = 0.0f;

			if (glm::length(forward) > 0.0f) forward = glm::normalize(forward);
			if (glm::length(right) > 0.0f) right = glm::normalize(right);

			controller.target += glm::dvec3(right) *
				static_cast<double>(controller.panVelocity.x);
			controller.target += glm::dvec3(forward) *
				static_cast<double>(controller.panVelocity.z);
		}

		// Damping.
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

		// Store full transform (position + rotation) in Transform.
		glm::dmat4 rotationMatrix = glm::mat4_cast(rotation);
		transform.matrix.data = glm::translate(glm::dmat4(1.0), position) * rotationMatrix;
	}
}

void globe_camera(ecs::World& world, const platform::InputState& input, float dt)
{
	const auto& pointer = input.pointer();
	const auto& keyboard = input.keyboard();

	auto view = world.view<Transform, GlobeCameraController>();
	for (auto entity : view)
	{
		auto& transform = view.get<Transform>(entity);
		auto& controller = view.get<GlobeCameraController>(entity);

		// Handle mouse input.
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
				// Pan (move target along globe surface).
				controller.panVelocity.x += dx * controller.panSensitivity * controller.distance;
				controller.panVelocity.y += -dy * controller.panSensitivity * controller.distance;
			}

			if (rightDown)
			{
				// Orbit (rotate around target).
				controller.orbitVelocity.x += -dx * controller.orbitSensitivity;
				controller.orbitVelocity.y += dy * controller.orbitSensitivity;
			}
		}
		else
		{
			controller.dragging = false;
		}

		// Handle scroll (zoom).
		auto [scrollX, scrollY] = pointer.scrollDelta();
		if (scrollY != 0.0)
		{
			controller.zoomVelocity +=
				static_cast<float>(-scrollY) * controller.zoomSensitivity;
		}

		// Handle keyboard input.
		// WASD for panning.
		glm::vec2 keyPan{ 0.0f };
		if (keyboard.isDown(platform::Key::W))
		{
			keyPan.y -= 1.0f;
		}
		if (keyboard.isDown(platform::Key::S))
		{
			keyPan.y += 1.0f;
		}
		if (keyboard.isDown(platform::Key::A))
		{
			keyPan.x += 1.0f;
		}
		if (keyboard.isDown(platform::Key::D))
		{
			keyPan.x -= 1.0f;
		}
		if (glm::length(keyPan) > 0.0f)
		{
			keyPan = glm::normalize(keyPan);
			controller.panVelocity += keyPan * controller.panSpeed *
				static_cast<float>(controller.distance) * dt;
		}

		// QE for orbit rotation.
		if (keyboard.isDown(platform::Key::Q))
		{
			controller.orbitVelocity.x -= controller.orbitSpeed * dt;
		}
		if (keyboard.isDown(platform::Key::E))
		{
			controller.orbitVelocity.x += controller.orbitSpeed * dt;
		}

		// RF for zoom.
		if (keyboard.isDown(platform::Key::R))
		{
			controller.zoomVelocity -= controller.zoomSpeed * dt;
		}
		if (keyboard.isDown(platform::Key::F))
		{
			controller.zoomVelocity += controller.zoomSpeed * dt;
		}

		// Apply orbit velocities.
		controller.yaw += controller.orbitVelocity.x;
		controller.pitch += controller.orbitVelocity.y;
		controller.pitch = std::clamp(controller.pitch,
			controller.minPitch, controller.maxPitch);

		// Apply zoom (exponential for large distance range).
		controller.distance *= (1.0 + static_cast<double>(controller.zoomVelocity));
		controller.distance = std::clamp(controller.distance,
			controller.minDistance, controller.maxDistance);

		// Damping.
		float dampFactor = std::exp(-controller.damping * dt);
		controller.panVelocity *= dampFactor;
		controller.orbitVelocity *= dampFactor;
		controller.zoomVelocity *= dampFactor;

		// Handle uninitialized target (before tileset loads).
		if (glm::length(controller.target) < 0.001)
		{
			// Default: position camera at origin looking forward.
			transform.matrix.data = glm::dmat4(1.0);
			continue;
		}

		// Compute local up at target (radial direction from Earth center).
		glm::dvec3 localUp = glm::normalize(controller.target);

		// Build local coordinate frame at target.
		// Use world Y as reference to find "east" direction.
		glm::dvec3 worldY{ 0.0, 1.0, 0.0 };
		glm::dvec3 east = glm::cross(worldY, localUp);
		if (glm::length(east) < 0.001)
		{
			// At poles, use X as east.
			east = glm::dvec3(1.0, 0.0, 0.0);
		}
		east = glm::normalize(east);
		glm::dvec3 north = glm::normalize(glm::cross(localUp, east));

		// Apply pan velocity to move target along globe surface.
		// Rotate east/north by yaw to match camera orientation.
		if (glm::length(controller.panVelocity) > 0.0001f)
		{
			double targetRadius = glm::length(controller.target);

			glm::dquat yawRotPan = glm::angleAxis(static_cast<double>(controller.yaw), localUp);
			glm::dvec3 panEast = yawRotPan * east;
			glm::dvec3 panNorth = yawRotPan * north;

			controller.target += panEast * static_cast<double>(controller.panVelocity.x);
			controller.target += panNorth * static_cast<double>(controller.panVelocity.y);

			// Re-project target onto globe surface (maintain distance from center).
			controller.target = glm::normalize(controller.target) * targetRadius;

			// Update local frame for new target position.
			localUp = glm::normalize(controller.target);
			east = glm::cross(worldY, localUp);
			if (glm::length(east) < 0.001)
			{
				east = glm::dvec3(1.0, 0.0, 0.0);
			}
			east = glm::normalize(east);
			north = glm::normalize(glm::cross(localUp, east));
		}

		// Apply yaw rotation around local up.
		glm::dquat yawRot = glm::angleAxis(static_cast<double>(controller.yaw), localUp);
		glm::dvec3 rotatedEast = yawRot * east;

		// Apply pitch rotation around rotated east axis.
		glm::dquat pitchRot = glm::angleAxis(static_cast<double>(controller.pitch), rotatedEast);
		glm::dvec3 offsetDir = pitchRot * localUp;

		// Camera position is target + offset.
		glm::dvec3 position = controller.target + offsetDir * controller.distance;

		// Camera looks at target, up is radial at camera position.
		glm::dvec3 forward = glm::normalize(controller.target - position);
		glm::dvec3 cameraUp = glm::normalize(position);

		// Ensure up is perpendicular to forward.
		glm::dvec3 right = glm::cross(forward, cameraUp);
		if (glm::length(right) < 0.001)
		{
			// Forward and up are parallel - use east as fallback.
			right = east;
		}
		right = glm::normalize(right);
		cameraUp = glm::cross(right, forward);

		// Build rotation matrix (column vectors: right, up, -forward for OpenGL convention).
		glm::dmat3 rotation{
			right,
			cameraUp,
			-forward
		};

		// Store transform.
		transform.matrix.data = glm::translate(glm::dmat4(1.0), position) *
			glm::dmat4(rotation);
	}
}

} // namespace engine::system
