#include "engine/FileSystemPlugin.hpp"

#include <utility>

#include "core/Assets.hpp"
#include "core/BytesLoader.hpp"
#include "core/FileSystem.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

void FileSystemPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(FileSystemPlugin, MainPlugin);
}

void FileSystemPlugin::build(Engine& engine)
{
	auto& fileSystem =
		engine.registry<Main>().ctx().emplace<core::FileSystem>();

	fileSystem.mount("engine", OP_ENGINE_ASSETS_DIRECTORY);

	for (auto& [mountPoint, root] : mounts)
	{
		fileSystem.mount(std::move(mountPoint), std::move(root));
	}

	// Generic asset loader.
	engine.registry<Main>().ctx().emplace<core::Assets<core::BytesLoader>>(
		core::BytesLoader{ &fileSystem });
}

} // namespace engine