#pragma once

#include <string>
#include <cstdint>

struct Settings
{
	std::string appName = "Outpoint";
	std::string appVersion = "1.0.0";

	uint32_t width = 1280;
	uint32_t height = 720;
	std::string title = appName + " " + appVersion;

};