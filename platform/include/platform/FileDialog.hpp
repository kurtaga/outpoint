#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>

namespace platform
{

struct FileFilter
{
	std::string name{};
	std::string extensions{}; // separated by a comma
};

using FileCallback = std::function<void(std::filesystem::path)>;

class FileDialog
{
public:
	void open(std::span<const FileFilter> filters, FileCallback callback);
};

} // namespace platform
