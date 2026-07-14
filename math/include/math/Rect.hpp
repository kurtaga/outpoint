#pragma once

namespace math
{

// General-purpose axis-aligned rectangle.
struct Rect
{
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    // Far edge coordinates (x + width, y + height).
    [[nodiscard]] constexpr float maxX() const noexcept
    {
	    return x + width;
    }

    [[nodiscard]] constexpr float maxY() const noexcept
    {
	    return y + height;
    }
	
    [[nodiscard]] constexpr float area() const noexcept
    {
	    return width * height;
    }

    constexpr bool operator==(const Rect&) const noexcept = default;
};

} // namespace math