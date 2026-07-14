#pragma once

#include <concepts>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "core/Time.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "graphics/Viewport.hpp"

namespace engine
{

struct CameraControllerInput
{
	double dtSec = 0.0;
	
	const KeyState& keyState;
	const MouseMotion& mouseMotion;
	const MouseButtonState& mouseButtonState;
	const MouseScroll& mouseScroll;

	// For unprojecting the cursor into a world-space ray (e.g. grab-pan):
	// the projection matrix (NDC<-view) and the pixel viewport (pixel<->NDC).
	glm::mat4 viewToClip{ 1.0f };
	graphics::Viewport viewport;
};

template<typename T>
concept CameraController = requires(T& controller,
	const Transform& current, const CameraControllerInput& input)
{
	{ controller.update(current, input) } -> std::convertible_to<Transform>;
};

template<CameraController Controller>
void drive_camera_controllers(entt::registry& registry)
{
	const KeyState& keyState = registry.ctx().get<KeyState>();
	const MouseMotion& mouseMotion = registry.ctx().get<MouseMotion>();
	const MouseButtonState& mouseButtonState =
		registry.ctx().get<MouseButtonState>();
	const MouseScroll& mouseScroll = registry.ctx().get<MouseScroll>();
	const double dtSec = registry.ctx().get<core::Time>().deltaSec();

	for (auto&& [entity, rendersTo, controller, transform, projection, camera] :
		registry.view<Relation<RendersTo>, Controller, Transform,
			PerspectiveProjection, Camera>().each())
	{
		const Window& window = registry.get<Window>(rendersTo);
		if (!window.isFocused)
		{
			continue;
		}

		// Same pixel viewport the renderer builds (Camera's normalized rect
		// scaled by the window), so picks match what's on screen.
		const graphics::Viewport viewport = graphics::Viewport::fromNormalized(
			camera.viewport.x, camera.viewport.y,
			camera.viewport.width, camera.viewport.height,
			window.instance.width(), window.instance.height());

		const CameraControllerInput input{
			dtSec, keyState, mouseMotion, mouseButtonState, mouseScroll,
			projection.toMatrix(viewport.aspectRatio()),
			viewport,
		};

		// Replace so that on_update<Transform> fires,
		// which TransformPlugin observes to recompute GlobalTransform.
		registry.replace<Transform>(entity,
			controller.update(transform, input));
	}
}

namespace controllers
{

template<CameraController Controller>
void add(Engine& engine)
{
	engine.addSystem<Main, PreUpdate>(&drive_camera_controllers<Controller>);
}

} // namespace controllers

struct CameraControllerPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine