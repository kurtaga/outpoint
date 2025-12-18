#pragma once

#include <array>
#include <filesystem>

#include <nlohmann/json.hpp>

#include "tiles/Tileset.hpp"

namespace tiles
{
	class TilesetJsonReader
	{
	public:
		explicit TilesetJsonReader(std::filesystem::path basePath)
			: basePath_(std::move(basePath))
		{
			basePath_ = basePath_.lexically_normal();
		}

		Tileset load(const std::filesystem::path& relativePath);

	private:
		Tile parseTile(const nlohmann::json& json);
		Content parseContent(const nlohmann::json& json);
		BoundingVolume parseBoundingVolume(const nlohmann::json& json);
		std::array<double, 16> parseTransform(const nlohmann::json& json);

		std::filesystem::path basePath_;
	};
}