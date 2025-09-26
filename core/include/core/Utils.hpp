#pragma once

#include <cstdint>
#include <filesystem>

namespace core
{
	std::filesystem::path asset_root();

	std::filesystem::path asset(const std::string& relative);

	uint32_t pack_rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);

	// Ignore alpha
	void unpack_rgb8(uint32_t packed, uint8_t& r, uint8_t& g, uint8_t& b);

	// Read alpha
	void unpack_rgba8(uint32_t packed, uint8_t& r, uint8_t& g, uint8_t& b,
		uint8_t& a);

	uint8_t u16_to_u8(uint16_t value);

	uint32_t ceil_divide(uint32_t num, uint32_t denom);

	int next_power_of_2(size_t n);

	template <class T>
	inline void hash_combine(std::size_t& seed, const T& v)
	{
		seed ^= std::hash<T>{}(v)+0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
	}

	template <typename T>
	void ensure_size(std::vector<T>& vector, size_t wantedSize)
	{
		if (vector.size() < wantedSize)
		{
			vector.resize(wantedSize);
		}
	}
}