#include "core/Utils.hpp"

#include <cstdint>
#include <filesystem>

namespace core::util
{

// TODO: works in debug
std::filesystem::path asset_root()
{
	// current_path() = working directory
	return std::filesystem::current_path()
		.parent_path() / "assets";
}

std::filesystem::path asset(const std::string& relative)
{
	return asset_root() / relative;
}

uint32_t pack_rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	return uint32_t(r)
		| (uint32_t(g) << 8)
		| (uint32_t(b) << 16)
		| (uint32_t(a) << 24);
}

void unpack_rgb8(uint32_t packed,
	uint8_t& r, uint8_t& g, uint8_t& b)
{
	r = packed & 0xFFu;
	g = (packed >> 8) & 0xFFu;
	b = (packed >> 16) & 0xFFu;
}

void unpack_rgba8(uint32_t packed, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a)
{
	r = static_cast<uint8_t>(packed & 0xFFu);
	g = static_cast<uint8_t>((packed >> 8) & 0xFFu);
	b = static_cast<uint8_t>((packed >> 16) & 0xFFu);
	a = static_cast<uint8_t>((packed >> 24) & 0xFFu);
}

uint8_t u16_to_u8(uint16_t value)
{
	return ((value & 0x00FFu) == 0u)
		? uint8_t(value >> 8) // faster if file used ×256
		: uint8_t((value + 128u) / 257); // rounded general case x257
}

uint32_t ceil_divide(uint32_t num, uint32_t denom)
{
	return (num + denom - 1) / denom;
}

int next_power_of_2(size_t n)
{
	int p = 1;
	while (p < n)
	{
		p <<= 1;
	}

	return p;
}

uint64_t round_up_to_multiple(uint64_t value, uint64_t multiple)
{
	if (multiple == 0)
	{
		return value;
	}

	// Arithmetic version (slower).
	// ((offset + align - 1) / align) * align;

	// Bitmask version (faster).
	return (value + (multiple - 1)) & ~(multiple - 1);
}

} // namespace core::util