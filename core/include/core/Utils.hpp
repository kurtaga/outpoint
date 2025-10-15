#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <chrono>

namespace core
{
	//enum class MemoryUnit
	//{
	//	B,
	//	KiB,
	//	MiB,
	//	GiB
	//};

	//inline float to_memory_unit(uint64_t bytes, MemoryUnit unit)
	//{
	//	switch (unit)
	//	{
	//	case MemoryUnit::KiB:
	//		return static_cast<float>(bytes) / 1024.0f;
	//	case MemoryUnit::MiB:
	//		return static_cast<float>(bytes) / (1024.0f * 1024.0f);
	//	case MemoryUnit::GiB:
	//		return static_cast<float>(bytes) / (1024.0f * 1024.0f * 1024.0f);
	//	default:
	//		return static_cast<float>(bytes);
	//	}
	//}

	//inline const char* to_string(MemoryUnit unit)
	//{
	//	switch (unit)
	//	{
	//	case MemoryUnit::KiB:
	//		return "KiB";
	//	case MemoryUnit::MiB:
	//		return "MiB";
	//	case MemoryUnit::GiB:
	//		return "GiB";
	//	default: return "B";
	//	}
	//}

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

	inline uint64_t round_up_to_multiple(uint64_t value, uint64_t multiple)
	{
		if (multiple == 0)
		{
			return value;
		}

		// Arithmetic version
		// ((offset + align - 1) / align) * align;
		
		// Bitmask version (faster)
		return (value + (multiple - 1)) & ~(multiple - 1);
	}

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

	template<typename Func>
	void time_it(const std::string& name, Func&& func)
	{
		auto start = std::chrono::high_resolution_clock::now();
		func();
		auto end = std::chrono::high_resolution_clock::now();
		auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
		std::cout << name << " took " << ms << " ms\n";
	}

	inline glm::quat decode_quaternion(const uint8_t* rot)
	{
		return glm::normalize(glm::quat(
			(rot[3] - 128.0f) / 128.0f, // w
			(rot[0] - 128.0f) / 128.0f, // x
			(rot[1] - 128.0f) / 128.0f, // y
			(rot[2] - 128.0f) / 128.0f  // z
		));
	}

	inline uint32_t decode_color(const uint8_t* color)
	{
		return pack_rgba8(color[0], color[1], color[2], color[3]);
		//return pack_rgba8(255, 0, 0, color[3]);

	}

	inline float to_KiB(uint64_t bytes)
	{
		return static_cast<float>(bytes) / (1024.0f);
	}

	inline float to_MiB(uint64_t bytes)
	{
		return static_cast<float>(bytes) / (1024.0f * 1024.0f);
	}
}