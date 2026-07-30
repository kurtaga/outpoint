#include "core/Hash.hpp"

#include <bit>
#include <cmath>
#include <cstdint>

namespace core::hash
{

void combine(std::size_t& seed, std::size_t hash)
{
	// Formula: seed ^= hash + 0x9e3779b9 + (seed << 6) + (seed >> 2)
	// The magic constant is the golden ratio's fractional part * 2^32.
	seed ^= hash + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

void field(std::size_t& seed, bool value)
{
	combine(seed, static_cast<std::size_t>(value));
}

void field(std::size_t& seed, float value)
{
	// Normalize -0.0f to 0.0f.
	if (value == 0.0f)
	{
		value = 0.0f;
	}

	// Normalize all NaNs to a single bit pattern.
	if (std::isnan(value))
	{
		// Canonical quiet NaN.
		combine(seed, static_cast<std::size_t>(0x7FC00000));
		return;
	}

	combine(seed, static_cast<std::size_t>(std::bit_cast<uint32_t>(value)));
}

void field(std::size_t& seed, double value)
{
	// Normalize -0.0 to 0.0.
	if (value == 0.0)
	{
		value = 0.0;
	}

	// Normalize all NaNs to a single bit pattern.
	if (std::isnan(value))
	{
		combine(seed, static_cast<std::size_t>(0x7FC00000u));
		return;
	}

	// Fold the 64-bit pattern into size_t rather than casting it. std::size_t is
	// 32-bit on wasm32, so a plain static_cast<size_t> would DROP the high 32
	// bits — catastrophic for small integer-valued doubles (0.0, 4.0, 8.0, ...),
	// whose sign/exponent bits live entirely in the high half while the low half
	// is all zero, so they would all hash identically. That collided every
	// radix-sort CURRENT_BIT pipeline in the hash-keyed pipeline cache on the
	// web (every pass got pass 0's pipeline), breaking the GPU sort in-browser
	// while native (64-bit size_t) was unaffected.
	const std::uint64_t bits = std::bit_cast<std::uint64_t>(value);
	combine(seed, static_cast<std::size_t>(
		static_cast<std::uint32_t>(bits) ^
		static_cast<std::uint32_t>(bits >> 32)));
}

void field(std::size_t& seed, std::string_view value)
{
	for (char c : value)
	{
		core::hash::field(seed, c);
	}
}

// Fold a 64-bit hash to 32-bit by XORing high and low halves.
// Preserves more entropy than simple truncation.
std::uint32_t fold_64_to_32(std::size_t hash)
{
	const auto x = static_cast<std::uint64_t>(hash);
	return static_cast<std::uint32_t>(x) ^ static_cast<std::uint32_t>(x >> 32);
}

} // namespace core::hash