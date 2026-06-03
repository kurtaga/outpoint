#pragma once

#include "platform/InputCodes.hpp"
#include "core/ButtonState.hpp"

namespace engine
{

class Engine;

using KeyState = core::ButtonState<platform::Key, platform::KeyCount>;

using MouseButtonState =
    core::ButtonState<platform::MouseButton, platform::MouseButtonCount>;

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

struct InputPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine