#include "platform/InputMapper.hpp"

#include <GLFW/glfw3.h>

#include "core/InputCodes.hpp"

namespace platform
{
	core::Key InputMapper::mapKey(int glfwKey)
	{
		switch (glfwKey)
		{
		case GLFW_KEY_W:
			return core::Key::W;
		case GLFW_KEY_A:
			return core::Key::A;
		case GLFW_KEY_S:
			return core::Key::S;
		case GLFW_KEY_D:
			return core::Key::D;
		case GLFW_KEY_Q:
			return core::Key::Q;
		case GLFW_KEY_E:
			return core::Key::E;
		case GLFW_KEY_R:
			return core::Key::R;
		case GLFW_KEY_F:
			return core::Key::F;
		case GLFW_KEY_SPACE:
			return core::Key::Space;
		case GLFW_KEY_ESCAPE:
			return core::Key::Escape;
		case GLFW_KEY_LEFT_SHIFT:
			return core::Key::Shift;
		default:
			return core::Key::Unknown;
		}
	}

	core::MouseButton InputMapper::mapMouseButton(int glfwMouseButton)
	{
		switch (glfwMouseButton)
		{
		case GLFW_MOUSE_BUTTON_LEFT:
			return core::MouseButton::Left;
		case GLFW_MOUSE_BUTTON_RIGHT:
			return core::MouseButton::Right;
		case GLFW_MOUSE_BUTTON_MIDDLE:
			return core::MouseButton::Middle;
		default:
			return core::MouseButton::Unknown;
		}
	}

	core::Action InputMapper::mapAction(int glfwAction)
	{
		switch (glfwAction)
		{
		case GLFW_RELEASE:
			return core::Action::Release;
		case GLFW_PRESS:
			return core::Action::Press;
		case GLFW_REPEAT:
			return core::Action::Repeat;
		default:
			return core::Action::Release; // default to release if unknown
		}
	}
}