#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <string_view>

namespace core::hash
{

// NOTE: When hashing exclude debug fields like labels/names.
// Two resources with identical functional state but different debug names
// should hash the same to enable deduplication.

// Boost-style hash combine.
void combine(std::size_t& seed, std::size_t hash);

// Hash integers directly.
template <typename Type>
	requires std::is_integral_v<Type>
void field(std::size_t& seed, Type value)
{
	combine(seed, static_cast<std::size_t>(value));
}

// Hash enums by their underlying integer.
// Don't rely on std::hash<Type> for enums we don't control.
template <typename Type>
	requires std::is_enum_v<Type>
void field(std::size_t& seed, Type value)
{
	field(seed, static_cast<std::underlying_type_t<Type>>(value));
}

// Explicit bool overload for bool-like wrapper types (e.g. wgpu::Bool).
// Preferred over float/double due to shorter conversion path.
void field(std::size_t& seed, bool value);

// Hash floats by their bit pattern, with normalization:
// - Negative zero (-0.0f) to positive zero (0.0f),
// - NaN to canonical NaN bit pattern (all NaNs hash the same).
void field(std::size_t& seed, float value);

void field(std::size_t& seed, double value);

void field(std::size_t& seed, std::string_view value);

// Safe to call even if input is already 32-bit (high half is zero).
std::uint32_t fold_64_to_32(std::size_t hash);

} // namespace core::hash
