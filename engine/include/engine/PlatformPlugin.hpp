#pragma once

#include "platform/FileDialog.hpp"

namespace engine
{

class Engine;

struct FileDialogOpenEvent
{
	platform::FileFilter filter;
};

struct FileSelectedEvent
{
	std::filesystem::path path;
};

struct PlatformPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
