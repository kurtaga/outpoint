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
		combine(seed, static_cast<std::size_t>(0x7FF8000000000000ULL));
		return;
	}

	combine(seed, static_cast<std::size_t>(std::bit_cast<uint64_t>(value)));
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
