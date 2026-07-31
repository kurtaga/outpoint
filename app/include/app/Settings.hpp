#pragma once

#include <string>
#include <cstdint>

namespace app
{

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

	std::string title = appName + " " + appVersion;

	// Window settings.
	std::uint32_t windowWidth = 1'920;
	std::uint32_t windowHeight = 1'080;
	bool windowResizable = true;

	// Camera settings.
	float fov = 80.0f;
	float nearPlane = 0.1f;
	// TODO: no far plane — the camera uses an infinite reverse-Z projection.
	// Add one here if we ever want to support a finite far plane.

	// Thread pool settings.
	std::size_t threadPoolThreadCount = 4; // number of worker threads in thread pool
};

} // namespace app