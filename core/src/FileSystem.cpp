#include "core/FileSystem.hpp"

#include <fstream>
#include <utility>

#include "core/Log.hpp"

namespace core
{

namespace // anonymous
{

std::optional<std::pair<std::string_view, std::string_view>>
splitMount(std::string_view uri)
{
	const std::size_t pos = uri.find(FileSystem::SEPARATOR);
	if (pos == std::string_view::npos)
	{
		return std::nullopt;
	}

	return std::pair{
		uri.substr(0, pos),
		uri.substr(pos + FileSystem::SEPARATOR.size())
	};
}

} // anonymous namespace

// TODO: rework logs and error handling across the file.

void FileSystem::mount(std::string mountPoint,
	const std::filesystem::path& source)
{
    mounts_.insert_or_assign(std::move(mountPoint), source.lexically_normal());
}

void FileSystem::unmount(std::string_view mountPoint)
{
    mounts_.erase(std::string(mountPoint));
}

bool FileSystem::hasMountFor(std::string_view uri) const
{
	const auto split = splitMount(uri);

	return !split || mounts_.contains(std::string(split->first));
}

std::optional<std::vector<std::byte>> FileSystem::readBytes(
    std::string_view uri) const
{
    const std::optional<std::filesystem::path> path = resolveUri(uri);
    if (!path)
    {
        OP_LOG_WARN("Failed to resolve path: {}", uri);
        return std::nullopt;
    }

    std::ifstream file(*path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        OP_LOG_WARN("Failed to open file: {}", path->string());
        return std::nullopt;
    }

    const std::streamsize size = file.tellg();
    if (size < 0)
    {
        OP_LOG_WARN("Failed to read file size: {}", path->string());
        return std::nullopt;
    }

    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (size > 0 && !file.read(reinterpret_cast<char*>(bytes.data()), size))
    {
        OP_LOG_WARN("Failed to read file: {}", path->string());
        return std::nullopt;
    }

    return bytes;
}

std::optional<std::filesystem::path> FileSystem::resolveUri(
	const std::string_view uri) const
{
	const auto split = splitMount(uri);
	if (!split)
	{
		return std::filesystem::path(uri); // bare path
	}

	const auto [mountPoint, relative] = *split;

	const auto it = mounts_.find(std::string(mountPoint));
	if (it == mounts_.end())
	{
		return std::nullopt;
	}

	const std::filesystem::path& source = it->second;
	std::filesystem::path resolvedPath =
		(source / relative).lexically_normal();

	// Reject paths that escape the mounted source (e.g. "app://../../secret").
	const std::filesystem::path relativeToSource =
		resolvedPath.lexically_relative(source);
	if (relativeToSource.empty() || *relativeToSource.begin() == "..")
	{
		return std::nullopt;
	}

	return resolvedPath;
}

} // namespace core