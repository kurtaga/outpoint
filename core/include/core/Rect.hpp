#pragma once

#include <cstdint>

namespace core
{

struct Rect
{
	uint32_t x = 0;
	uint32_t y = 0;
	uint32_t width = 1;
	uint32_t height = 1;

	Rect() = default;

	Rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
		: x(x), y(y), width(width), height(height)
	{
	}

	Rect(uint32_t width, uint32_t height)
		: x(0), y(0), width(width), height(height)
	{
	}

	[[nodiscard]] float aspectRatio() const noexcept
	{
		return height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
	}

	[[nodiscard]] bool contains(uint32_t px, uint32_t py) const noexcept
	{
		return px >= x && px < x + width && py >= y && py < y + height;
	}

	[[nodiscard]] uint32_t area() const noexcept
	{
		return width * height;
	}

	bool operator==(const Rect& other) const = default;
};

} // namespace core
