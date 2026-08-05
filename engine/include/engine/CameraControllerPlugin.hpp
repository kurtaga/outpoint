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

namespace engine
{

struct CameraControllerInput
{
	double dtSec = 0.0;

	const KeyState& keyState;
	const MouseButtonState& mouseButtonState;
	const MouseMotion& mouseMotion;
	const MouseScroll& mouseScroll;

	math::Rectangle<std::uint32_t> pixelViewport;

	glm::mat4 viewToClip{ 1.0f };
};

template<typename Type>
concept CameraController = requires(Type& controller,
	const LocalTransform& current, const CameraControllerInput& input)
{
	{ controller.update(current, input) } ->
		std::convertible_to<LocalTransform>;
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

	// FIXME: ControllerType could be an empty component or not.
	// Iterate by entity as a empty components are not
	// stored by entt (ETO optimization).
	// Iterating by entity works whether ControllerType is empty or not.
	// Then use "if constexpr (std::is_empty_v<ControllerType>)".
	for (auto&& [entity, controller, camera, projection,
		transform, rendersTo] :
		registry.view<ControllerType, ActiveCamera, Camera,
			PerspectiveProjection, LocalTransform,
			Relation<RendersTo>>().each())
	{
		const Window& window = registry.get<Window>(rendersTo);
		if (!window.isFocused)
		{
			continue;
		}

		const auto* inputCaptured = registry.try_get<InputCaptured>(rendersTo);
		const bool isMouseCaptured =
			inputCaptured && inputCaptured->isMouseCaptured;
		const bool isKeyboardCaptured =
			inputCaptured && inputCaptured->isKeyboardCaptured;

		// Only control the camera whose viewport is currently
		// under the cursor.
		// This supports split-screen camera controlling.
		if (!camera.pixelViewport.contains(mouseMotion.x, mouseMotion.y))
		{
			continue;
		}

		OP_CHECK(!camera.pixelViewport.isEmpty() &&
			"Pixel viewport is empty");
		// Viewport is not empty, thus viewport height is not 0,
		// thus aspect ratio is valid.
		const float aspectRatio = *camera.pixelViewport.aspectRatio();
		// TODO: we are computing view to clip matrix twice (also in
		// extract_cameras system).
		const glm::mat4 viewToClip = projection.toMatrix(aspectRatio);

		const CameraControllerInput input{
			dtSec,
			isKeyboardCaptured ? DEFAULT_KEY_STATE : keyState,
			isMouseCaptured ? DEFAULT_MOUSE_BUTTON_STATE : mouseButtonState,
			isMouseCaptured ? DEFAULT_MOUSE_MOTION : mouseMotion,
			isMouseCaptured ? DEFAULT_MOUSE_SCROLL : mouseScroll,
			camera.pixelViewport,
			viewToClip,
		};

		registry.replace<LocalTransform>(entity,
			controller.update(transform, input));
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