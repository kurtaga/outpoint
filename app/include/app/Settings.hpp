#pragma once

#include <string>
#include <cstdint>

struct Version
{
	int major;
	int minor;
	int patch;

	operator std::string() const
	{
		return std::to_string(major) + "." + std::to_string(minor) + "."
			+ std::to_string(patch);
	}
};

inline std::string operator+(const std::string& lhs, const Version& rhs)
{
	return lhs + std::string(rhs);
}
inline std::string operator+(const char* lhs, const Version& rhs)
{
	return std::string(lhs) + std::string(rhs);
}

struct Settings
{
	std::string appName = "Outpoint";
	Version appVersion = { 1, 0, 0 };

	uint32_t width = 1'920;
	uint32_t height = 1'080;
	
	// Camera settings
	float fov = 80.0f;
	float near = 0.1f;
	float far = 100050.0f;

	size_t threadCount = 4; // number of worker threads in thread pool

	size_t maxPointCount = 12'500'000;
	float pointSize = 50.0f; // cm
	float clodFactor = 0.2f;
	
	std::string title = appName + " " + appVersion;
};