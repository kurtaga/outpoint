#pragma once

#include <cstdint>
#include <type_traits>
#include <string_view>

namespace core::hash
{

// NOTE: When hashing exclude debug fields like labels/names.
// Two resources with identical functional state but different debug names
// should hash the same to enable deduplication.

void combine(std::uint64_t& seed, std::uint64_t value);

// Hash integers directly. Widened to 64-bit, so nothing up to 64 bits is lost.
template <typename Type>
	requires std::is_integral_v<Type>
void field(std::uint64_t& seed, Type value)
{
	combine(seed, static_cast<std::uint64_t>(value));
}

// Hash enums by their underlying integer.
// Don't rely on std::hash<Type> for enums we don't control.
template <typename Type>
	requires std::is_enum_v<Type>
void field(std::uint64_t& seed, Type value)
{
	field(seed, static_cast<std::underlying_type_t<Type>>(value));
}

// Explicit bool overload for bool-like wrapper types (e.g. wgpu::Bool).
// Preferred over float/double due to shorter conversion path.
void field(std::uint64_t& seed, bool value);

// Hash floats by their bit pattern, with normalization:
// - Negative zero (-0.0f) to positive zero (0.0f),
// - NaN to a canonical bit pattern (all NaNs hash the same).
void field(std::uint64_t& seed, float value);

void field(std::uint64_t& seed, double value);

void field(std::uint64_t& seed, std::string_view value);

} // namespace core::hash

namespace core
{

// Hashing customization point for cache keys. Specialize per key type, building
// the value with core::hash::field/combine, and return a full-width 64-bit hash.
// Used instead of std::hash: std::hash returns std::size_t, which is 32-bit on
// wasm32 (and 32-bit ARM) — it both shrinks the hash space and truncates wider
// fields. A fixed uint64_t keeps cache keys full-width and identical on every
// platform. The primary is intentionally left undefined so a missing
// specialization is a compile error, not a silent fallback.
template<typename Type>
struct Hasher;

} // namespace core
