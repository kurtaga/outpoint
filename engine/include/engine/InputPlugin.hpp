 #pragma once

#include "platform/InputCodes.hpp"
#include "core/PressState.hpp"

namespace engine
{

class Engine;

using KeyState = core::PressState<platform::Key, platform::KeyCount>;

using MouseButtonState =
    core::PressState<platform::MouseButton, platform::MouseButtonCount>;

struct MouseMotion
{
	double x = 0;
	double y = 0;
	double deltaX = 0;
	double deltaY = 0;

	void clear()
	{
		deltaX = 0;
		deltaY = 0;
	}
};

struct MouseScroll
{
	double deltaX = 0;
	double deltaY = 0;

	void clear()
	{
		deltaX = 0;
		deltaY = 0;
	}
};

// Is input already captured by something external?
// E.g. captured by ui::UiPlugin.
struct IsInputCaptured
{
	bool isMouseCaptured = false;
	bool isKeyboardCaptured = false;
};

// TODO: think about better naming.
// Is this entity supposed to act on input?
// In other words is this camera's viewport focused.
struct IsInputFocused
{
};

// Component placed on a window.
struct MousePosition
{
	double x = 0;
	double y = 0;
};

// TODO: currently we use these to avoid camera controller
// moving the camera, when user interacts with UI.
// Think about a possibly better solution.
inline constexpr KeyState DEFAULT_KEY_STATE{};
inline constexpr MouseButtonState DEFAULT_MOUSE_BUTTON_STATE{};
inline constexpr MouseMotion DEFAULT_MOUSE_MOTION{};
inline constexpr MouseScroll DEFAULT_MOUSE_SCROLL{};

struct InputPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine