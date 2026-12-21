#include "gltf/GltfPlugin.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/FileSystem.hpp"
#include "core/Log.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PlatformPlugin.hpp"
#include "gltf/Gltf.hpp"

namespace gltf
{

namespace // anonymous
{

bool is_glb(const std::filesystem::path& path)
{
	std::string extension = path.extension().string();
	std::ranges::transform(extension, extension.begin(),
		[](const unsigned char character)
		{
			return static_cast<char>(std::tolower(character));
		});

	return extension == ".glb";
}

void on_file_selected(
	entt::registry& registry, const engine::FileSelectedEvent& event)
{
	if (!is_glb(event.path))
	{
		return; // another format's file
	}

	const std::optional<std::vector<std::byte>> bytes =
		registry.ctx().get<core::FileSystem>().readBytes(event.path.string());
	if (!bytes)
	{
		return;
	}

	std::optional<LoadedGltfModel> model = read_model(*bytes);
	if (!model)
	{
		// read_model already logged why.
		OP_LOG_ERROR("glTF: could not load {}", event.path.string());
		return;
	}

	spawn(registry, std::move(*model));
}

} // anonymous namespace

void GltfPlugin::require(engine::Engine& engine)
{
	// Owns the file dialog and FileSelectedEvent.
	OP_REQUIRE_PLUGIN(GltfPlugin, engine::PlatformPlugin);
	// Owns the core::FileSystem the files are read through.
	OP_REQUIRE_PLUGIN(GltfPlugin, engine::FileSystemPlugin);
}

void GltfPlugin::build(engine::Engine& engine)
{
	entt::registry& registry = engine.registry<engine::Main>();

	registry.ctx()
		.get<entt::dispatcher>()
		.sink<engine::FileSelectedEvent>()
		.connect<&on_file_selected>(registry);
}

} // namespace gltf
