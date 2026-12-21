#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace engine
{

class Engine;

struct FileSystemPlugin
{
	std::vector<std::pair<std::string, std::filesystem::path>> mounts;

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
