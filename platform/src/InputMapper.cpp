#include "platform/InputMapper.hpp"

#include "core/Codes.hpp"
#include "GLFW/glfw3.h"

namespace platform
{
	core::codes::Key InputMapper::mapKey(int glfwKey)
	{
		switch (glfwKey)
		{
		case GLFW_KEY_W:
			return core::codes::Key::W;
		case GLFW_KEY_A:
			return core::codes::Key::A;
		case GLFW_KEY_S:
			return core::codes::Key::S;
		case GLFW_KEY_D:
			return core::codes::Key::D;
		case GLFW_KEY_SPACE:
			return core::codes::Key::Space;
		case GLFW_KEY_ESCAPE:
			return core::codes::Key::Escape;
		default:
			return core::codes::Key::Unknown;
		}
	}

	core::codes::MouseButton InputMapper::mapMouseButton(int glfwMouseButton)
	{
		switch (glfwMouseButton)
		{
		case GLFW_MOUSE_BUTTON_LEFT:
			return core::codes::MouseButton::Left;
		case GLFW_MOUSE_BUTTON_RIGHT:
			return core::codes::MouseButton::Right;
		case GLFW_MOUSE_BUTTON_MIDDLE:
			return core::codes::MouseButton::Middle;
		default:
			return core::codes::MouseButton::Unknown;
		}
	}

	core::codes::Action InputMapper::mapAction(int glfwAction)
	{
		switch (glfwAction)
		{
		case GLFW_RELEASE:
			return core::codes::Action::Release;
		case GLFW_PRESS:
			return core::codes::Action::Press;
		case GLFW_REPEAT:
			return core::codes::Action::Repeat;
		default:
			return core::codes::Action::Release; // default to release if unknown
		}
	}
}