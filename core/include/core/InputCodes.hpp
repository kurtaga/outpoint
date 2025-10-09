#pragma once

#include <cstdint>

namespace core
{
	enum class Key : uint16_t
	{
		Unknown = 0,
		W, // becomes 1
		A, // 2
		S, // 3
		D,
		Q,
		E,
		R,
		F,
		Space,
		Shift,
		Escape
	};

	enum class MouseButton : uint8_t
	{
		Unknown = 0,
		Left,
		Right,
		Middle,
		Button4,
		Button5,
		Button6,
		Button7,
		Button8
	};

	enum class Action : uint8_t
	{
		Release = 0,
		Press,
		Repeat
	};
}