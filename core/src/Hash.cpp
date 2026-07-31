#include "core/Hash.hpp"

#include <bit>
#include <cmath>
#include <cstdint>

namespace core::hash
{

void combine(std::uint64_t& seed, std::uint64_t value)
{
	// splitmix64 finalizer applied to (seed + golden ratio + value). Strong
	// avalanche: every input bit affects the whole 64-bit result, so even
	// narrowing the final hash to a 32-bit size_t (e.g. a wasm cache-map key)
	// keeps distinct keys distinct. 0x9e3779b97f4a7c15 is the 64-bit golden
	// ratio (the classic boost combine used the 32-bit 0x9e3779b9).
	std::uint64_t x = seed + 0x9e3779b97f4a7c15ULL + value;
	x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
	x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
	seed = x ^ (x >> 31);
}

void field(std::uint64_t& seed, bool value)
{
	combine(seed, static_cast<std::uint64_t>(value));
}

void field(std::uint64_t& seed, float value)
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
		combine(seed, 0x7FC00000ULL);
		return;
	}

	combine(seed, std::bit_cast<std::uint32_t>(value));
}

void field(std::uint64_t& seed, double value)
{
	// Normalize -0.0 to 0.0.
	if (value == 0.0)
	{
		value = 0.0;
	}

	// Normalize all NaNs to a single bit pattern.
	if (std::isnan(value))
	{
		combine(seed, 0x7FF8000000000000ULL);
		return;
	}

	// The whole 64-bit pattern goes in — the accumulator is 64-bit, so nothing
	// is truncated. (The old code cast to size_t here and dropped the high 32
	// bits on wasm32, collapsing small integer doubles like the radix sort's
	// CURRENT_BIT constants to the same hash and breaking the pipeline cache.)
	combine(seed, std::bit_cast<std::uint64_t>(value));
}

void field(std::uint64_t& seed, std::string_view value)
{
	for (char c : value)
	{
		core::hash::field(seed, c);
	}
}

} // namespace core::hash