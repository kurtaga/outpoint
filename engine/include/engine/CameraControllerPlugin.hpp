#pragma once

#include <concepts>
#include <string>
#include <type_traits>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "core/Time.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/UiPlugin.hpp"
#include "graphics/Viewport.hpp"

namespace engine
{

// TODO: currently we use these to avoid camera controller
// moving the camera, when user interacts with UI.
// Think about a possibly better solution.
inline const KeyState DEFAULT_KEY_STATE{};
inline const MouseButtonState DEFAULT_MOUSE_BUTTON_STATE{};
inline const MouseMotion DEFAULT_MOUSE_MOTION{};
inline const MouseScroll DEFAULT_MOUSE_SCROLL{};

struct CameraControllerInput
{
	double dtSec = 0.0;
	
	const KeyState& keyState;
	const MouseButtonState& mouseButtonState;
	const MouseMotion& mouseMotion;
	const MouseScroll& mouseScroll;

	glm::mat4 viewToClip{ 1.0f };
	graphics::Viewport viewport;
};

template<typename Type>
concept CameraController = requires(Type& controller,
	const Transform& current, const CameraControllerInput& input)
{
	{ controller.update(current, input) } -> std::convertible_to<Transform>;
};

template<CameraController ControllerType>
void update_camera_controllers(entt::registry& registry)
{
	const KeyState& keyState = registry.ctx().get<KeyState>();
	const MouseMotion& mouseMotion = registry.ctx().get<MouseMotion>();
	const MouseButtonState& mouseButtonState =
		registry.ctx().get<MouseButtonState>();
	const MouseScroll& mouseScroll = registry.ctx().get<MouseScroll>();
	const double dtSec = registry.ctx().get<core::Time>().deltaSec();

	// NOTE: iterate by entity, not via .each() as a stateless component
	// is not stored by entt as an optimization (ETO).
	// Iterating by entity works whether ControllerType is empty or carries state.
	for (const entt::entity entity :
		registry.view<Relation<RendersTo>, ControllerType, Transform,
			PerspectiveProjection, Camera>())
	{
		const Relation<RendersTo>& rendersTo =
			registry.get<Relation<RendersTo>>(entity);

		const Window& window = registry.get<Window>(rendersTo);
		if (!window.isFocused)
		{
			continue;
		}

		const auto* capture = registry.try_get<UiInputCapture>(rendersTo);
		const bool uiWantsMouse = capture && capture->wantsMouse;
		const bool uiWantsKeyboard = capture && capture->wantsKeyboard;

		const Camera& camera = registry.get<Camera>(entity);

		const graphics::Viewport viewport = graphics::Viewport::fromNormalized(
			camera.viewport.x, camera.viewport.y,
			camera.viewport.width, camera.viewport.height,
			window.platform.width(), window.platform.height());

		const PerspectiveProjection& projection =
			registry.get<PerspectiveProjection>(entity);
		const Transform& transform = registry.get<Transform>(entity);

		const CameraControllerInput input{
			dtSec,
			uiWantsKeyboard ? DEFAULT_KEY_STATE : keyState,
			uiWantsMouse ? DEFAULT_MOUSE_BUTTON_STATE : mouseButtonState,
			uiWantsMouse ? DEFAULT_MOUSE_MOTION : mouseMotion,
			uiWantsMouse ? DEFAULT_MOUSE_SCROLL : mouseScroll,
			projection.toMatrix(viewport.aspectRatio()),
			viewport,
		};

		// Replace so that on_update<Transform> fires,
		// which TransformPlugin observes to recompute GlobalTransform.
		if constexpr (std::is_empty_v<ControllerType>)
		{
			// Empty component is not stored by entt (ETO),
			// so build a throwaway ControllerType{}.
			registry.replace<Transform>(entity,
				ControllerType{}.update(transform, input));
		}
		else
		{
			registry.replace<Transform>(entity,
				registry.get<ControllerType>(entity).update(transform, input));
		}
	}
}

namespace controllers
{

template<CameraController ControllerType>
void add(Engine& engine)
{
	// OP_ADD_SYSTEM macro stringify wouldn't resolve template type,
	// so do not use the macro, do it manually.
	engine.addSystem<Main, Update>(&update_camera_controllers<ControllerType>)
		.label(std::string(type::label<ControllerType>()));
}

} // namespace controllers

struct CameraControllerPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine