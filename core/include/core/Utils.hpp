#pragma once

#include <cstdint>

namespace core::utils
{
	inline uint32_t pack_rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
	{
		return uint32_t(r)
			| (uint32_t(g) << 8)
			| (uint32_t(b) << 16)
			| (uint32_t(a) << 24);
	}

	inline void unpack_rgba8(uint32_t packed, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a)
	{
		r = static_cast<uint8_t>(packed & 0xFFu);
		g = static_cast<uint8_t>((packed >> 8) & 0xFFu);
		b = static_cast<uint8_t>((packed >> 16) & 0xFFu);
		a = static_cast<uint8_t>((packed >> 24) & 0xFFu);
	}

	inline uint8_t u16_to_u8(unsigned short inputValue)
	{
		uint16_t value = static_cast<uint16_t>(inputValue);
		return ((value & 0x00FFu) == 0u)
			? uint8_t(value >> 8)       // faster if file used ×256
			: uint8_t((value + 128u) / 257); // rounded general case x257
	}

	//inline uint8_t u16_to_u8(uint16_t value)
	//{
	//	return ((value & 0x00FFu) == 0u)
	//		? uint8_t(value >> 8)       // faster if file used ×256
	//		: uint8_t((value + 128u) / 257); // rounded general case x257
	//}
}