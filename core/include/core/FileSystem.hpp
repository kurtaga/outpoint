#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace core
{

// TODO: rework this virtual file system abstraction.
// It is currently bare minimum and slightly experimental.
class FileSystem
{
public:
    static constexpr std::string_view SEPARATOR = "://";

    void mount(std::string mountPoint,
    	const std::filesystem::path& source);

    void unmount(std::string_view mountPoint);

	[[nodiscard]] bool hasMountFor(std::string_view uri) const;

    [[nodiscard]] std::optional<std::vector<std::byte>> readBytes(
        std::string_view uri) const;

private:
	// A bare path (no separator) is used directly.
	// A "mountPoint://path" resolves against its mounted root,
	// or std::nullopt if the mount point is unknown or
	// the path escapes that root.
	[[nodiscard]] std::optional<std::filesystem::path> resolveUri(
		std::string_view uri) const;

    std::unordered_map<std::string, std::filesystem::path> mounts_;
};

} // namespace core