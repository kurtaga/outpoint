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

	[[nodiscard]] constexpr ArithmeticType area() const noexcept
	{
		return width * height;
	}

	// Templated on the point type so comparing for example
	// a double point against a uint32_t rectangle is done
	// in the point's double domain.
	template<Arithmetic PointArithmeticType>
	[[nodiscard]] constexpr bool contains(
		PointArithmeticType px, PointArithmeticType py) const noexcept
	{
		return px >= static_cast<PointArithmeticType>(x) &&
			px < static_cast<PointArithmeticType>(maxX()) &&
			py >= static_cast<PointArithmeticType>(y) &&
			py < static_cast<PointArithmeticType>(maxY());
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
