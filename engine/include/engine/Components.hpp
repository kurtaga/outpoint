#pragma once

// ECS components for the engine.

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/Rect.hpp"
#include "core/Matrix.hpp"
#include "renderer/Buffer.hpp"

namespace engine
{

// World-space transform in double precision.
// Used for absolute positions (e.g., ECEF coordinates) that exceed float precision.
struct Transform
{
	core::Matrix4d matrix;

	Transform() = default;

	explicit Transform(const core::Matrix4d& m)
		: matrix(m)
	{
	}

	explicit Transform(const glm::dmat4& m)
		: matrix(m)
	{
	}

	[[nodiscard]] glm::dvec3 position() const
	{
		return glm::dvec3(matrix.data[3]);
	}

	[[nodiscard]] glm::dquat rotationQuaternion() const
	{
		return glm::quat_cast(glm::dmat3(matrix.data));
	}

	[[nodiscard]] glm::dmat3 rotationMatrix() const
	{
		return glm::dmat3(matrix.data);
	}

	[[nodiscard]] glm::dvec3 forward() const
	{
		return -glm::normalize(glm::dvec3(matrix.data[2]));
	}

	[[nodiscard]] glm::dvec3 right() const
	{
		return glm::normalize(glm::dvec3(matrix.data[0]));
	}

	[[nodiscard]] glm::dvec3 up() const
	{
		return glm::normalize(glm::dvec3(matrix.data[1]));
	}
};

// Camera projection and viewport settings.
struct Camera
{
	core::Rect viewport{ 0, 0, 1, 1 };

	float verticalFov = glm::radians(60.0f);

	float near = 0.1f;
	float far = 10000.0f;
};

// Tag component marking the active camera for rendering.
struct ActiveCamera {};

// Orbit camera controller component.
struct OrbitCameraController
{
	// State (target in double precision for ECEF coordinates).
	glm::dvec3 target{ 0.0 };
	float yaw = 0.0f;
	float pitch = glm::radians(-0.0f);
	float distance = -10.0f;

	// Mouse sensitivity.
	float orbitSensitivity = 0.005f;
	float panSensitivity = 0.002f;
	float zoomSensitivity = 0.1f;

	// Keyboard speeds.
	float panSpeed = 1.0f;
	float orbitSpeed = 1.5f;
	float zoomSpeed = 2.0f;

	// Constraints.
	float minPitch = glm::radians(-89.0f);
	float maxPitch = glm::radians(-1.0f);
	float minDistance = 0.1f;
	float maxDistance = 1000000.0f;

	// Damping.
	float damping = 8.0f;

	// Velocities (internal).
	glm::vec3 panVelocity{ 0.0f };
	glm::vec2 orbitVelocity{ 0.0f };
	float zoomVelocity = 0.0f;

	// Input state (internal).
	bool dragging = false;
	double lastPointerX = 0.0;
	double lastPointerY = 0.0;
};

// Point cloud render data.
struct PointCloud
{
	renderer::Buffer vertexBuffer;

	// WebGPU draw() counts are 32-bit.
	uint32_t count = 0;

	// Average spacing between points, used for CLOD dithering.
	float pointSpacingMeters = 1.0f;
};

struct GaussianSplat
{
	renderer::Buffer gaussianBuffer;
	renderer::Buffer depthBuffer;
	renderer::Buffer indexBuffer;

	uint32_t count = 0;
};

// Tag component - entities with this are excluded from rendering.
// Used by tiles3d for visibility sync with cesium-native's LOD system.
struct Hidden {};

// Globe camera controller - orbits around target with radial up.
// Like OrbitCameraController but up = normalize(cameraPosition) for globe rendering.
struct GlobeCameraController
{
	// Target point in ECEF (double precision for globe coordinates).
	glm::dvec3 target{ 0.0 };

	// Orbit angles.
	float yaw = 0.0f;
	float pitch = glm::radians(-45.0f);  // Looking down at 45 degrees

	// Distance from target.
	double distance = 1000.0;

	// Mouse sensitivity.
	float panSensitivity = 0.002f;
	float orbitSensitivity = 0.005f;
	float zoomSensitivity = 0.1f;

	// Keyboard speeds.
	float panSpeed = 1.0f;
	float orbitSpeed = 1.5f;
	float zoomSpeed = 2.0f;

	// Constraints.
	float minPitch = glm::radians(-89.0f);
	float maxPitch = glm::radians(-1.0f);
	double minDistance = 10.0;
	double maxDistance = 50000000.0;

	// Damping.
	float damping = 8.0f;

	// Velocities (internal).
	glm::vec2 panVelocity{ 0.0f };
	glm::vec2 orbitVelocity{ 0.0f };
	float zoomVelocity = 0.0f;

	// Input state (internal).
	bool dragging = false;
	double lastPointerX = 0.0;
	double lastPointerY = 0.0;
};

} // namespace engine
