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

namespace engine
{

struct CameraControllerInput
{
	const KeyState& keyState;
	const MouseMotion& mouseMotion;
	const MouseButtonState& mouseButtonState;
	double dtSec = 0.0;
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
	const CameraControllerInput input{
		registry.ctx().get<KeyState>(),
		registry.ctx().get<MouseMotion>(),
		registry.ctx().get<MouseButtonState>(),
		registry.ctx().get<core::Time>().deltaSec(),
	};

	for (auto&& [entity, rendersTo, controller, transform] :
		registry.view<Relation<RendersTo>, Controller, Transform>().each())
	{
		if (!registry.get<Window>(rendersTo).isFocused)
		{
			continue;
		}

		// Replace so that  on_update<Transform> fires,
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