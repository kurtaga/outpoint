#pragma once

#include <optional>
#include <type_traits>

namespace math
{

template<typename Type>
concept Arithmetic = std::is_arithmetic_v<Type>;

// General-purpose axis-aligned rectangle.
template<Arithmetic ArithmeticType>
struct Rectangle
{
    ArithmeticType x{};
    ArithmeticType y{};
    ArithmeticType width{};
    ArithmeticType height{};

    // Far edge coordinates (x + width, y + height).
    [[nodiscard]] constexpr ArithmeticType maxX() const noexcept
    {
	    return x + width;
    }

    [[nodiscard]] constexpr ArithmeticType maxY() const noexcept
    {
	    return y + height;
    }
	
    // Whether the point (px, py) lies within the rectangle. Templated on the
    // point type so comparing e.g. a double cursor against a uint32_t rect is
    // done in the point's domain (casting a negative coordinate to an unsigned
    // rect type would be undefined behaviour).
    template<Arithmetic PointType>
    [[nodiscard]] constexpr bool contains(PointType px,
	    PointType py) const noexcept
    {
	    return px >= static_cast<PointType>(x)
		    && px < static_cast<PointType>(maxX())
		    && py >= static_cast<PointType>(y)
		    && py < static_cast<PointType>(maxY());
    }

    [[nodiscard]] constexpr float area() const noexcept
    {
	    return width * height;
    }

    [[nodiscard]] constexpr bool isEmpty() const noexcept
    {
	    return width == ArithmeticType{} || height == ArithmeticType{};
    }

    [[nodiscard]] constexpr std::optional<float> aspectRatio() const noexcept
    {
        if (height == ArithmeticType{})
        {
            return std::nullopt;
        }

        return static_cast<float>(width) / static_cast<float>(height);
    }

    constexpr bool operator==(const Rectangle&) const noexcept = default;
};

} // namespace math