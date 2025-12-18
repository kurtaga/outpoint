#include "tiles/TilesetJsonReader.hpp"

#include <fstream>

#include <nlohmann/json.hpp>

namespace tiles
{
	Tileset TilesetJsonReader::load(const std::filesystem::path& relativePath)
	{
		if (relativePath.is_absolute())
		{
			throw std::runtime_error("Tileset path must be relative to base path");
		}

		std::filesystem::path path = (basePath_ / relativePath).lexically_normal();

		std::ifstream file{ path };
		if (!file)
		{
			throw std::runtime_error("Failed to open tileset " + path.string());
		}

		nlohmann::json json;
		file >> json;

		Tileset tileset;

		if (!json.contains("geometricError"))
		{
			throw std::runtime_error("Tileset is missing required property 'geometricError'");
		}

		tileset.geometricError = json.at("geometricError").get<double>();

		if (json.contains("extensions"))
		{
			tileset.extensions = json.at("extensions").get<std::vector<std::string>>();
		}

		if (!json.contains("root"))
		{
			throw std::runtime_error("Tileset is missing required property 'root'");
		}

		tileset.root = parseTile(json.at("root"));

		return tileset;
	}

	Tile TilesetJsonReader::parseTile(const nlohmann::json& json)
	{
		Tile tile;

		if (!json.contains("boundingVolume"))
		{
			throw std::runtime_error("Tile is missing required property 'boundingVolume'");
		}

		tile.boundingVolume = parseBoundingVolume(json.at("boundingVolume"));

		if (!json.contains("geometricError"))
		{
			throw std::runtime_error("Tile is missing required property 'geometricError'");
		}

		tile.geometricError = json.at("geometricError").get<double>();

		if (json.contains("transform"))
		{
			tile.transform = parseTransform(json.at("transform"));
		}

		if (json.contains("refine"))
		{
			const std::string refine = json.at("refine").get<std::string>();
			if (refine == "ADD")
			{
				tile.refinement = Refinement::Add;
			}
			else if (refine == "REPLACE")
			{
				tile.refinement = Refinement::Replace;
			}
			else
			{
				throw std::runtime_error("Unknown refinement type: " + refine);
			}
		}

		if (json.contains("content"))
		{
			tile.contents.push_back(parseContent(json.at("content")));
		}

		if (json.contains("contents"))
		{
			for (const auto& content : json.at("contents"))
			{
				tile.contents.push_back(parseContent(content));
			}
		}

		if (json.contains("children"))
		{
			for (const auto& child : json.at("children"))
			{
				tile.children.push_back(parseTile(child));
			}
		}

		if (tile.contents.empty() && tile.children.empty())
		{
			throw std::runtime_error("Tile has neither content nor children");
		}

		return tile;
	}

	Content TilesetJsonReader::parseContent(const nlohmann::json& json)
	{
		Content content;

		if (!json.contains("uri"))
		{
			throw std::runtime_error("Tile content is missing required property 'uri'");
		}

		content.uri = json.at("uri").get<std::string>();

		if (json.contains("boundingVolume"))
		{
			content.boundingVolume = parseBoundingVolume(json.at("boundingVolume"));
		}

		if (json.contains("group"))
		{
			content.group = json.at("group").get<int64_t>();
		}

		return content;
	}

	BoundingVolume TilesetJsonReader::parseBoundingVolume(const nlohmann::json& json)
	{
		if (json.contains("box"))
		{
			const auto& jsonBox = json.at("box");

			if (!jsonBox.is_array() || jsonBox.size() != 12)
			{
				throw std::runtime_error("Bounding volume box must be an array of 12 numbers");
			}

			BoundingVolumeBox box{};
			for (size_t i = 0; i < 12; i++)
			{
				box.values[i] = jsonBox[i].get<double>();
			}

			return BoundingVolume{ box };
		}
		else
		{
			throw std::runtime_error("Only box boundingVolume is supported");
		}
	}

	std::array<double, 16> TilesetJsonReader::parseTransform(const nlohmann::json& json)
	{
		if (!json.is_array() || json.size() != 16)
		{
			throw std::runtime_error("Transform must be an array of 16 numbers");
		}

		std::array<double, 16> transform{};
		for (size_t i = 0; i < 16; i++)
		{
			transform[i] = json[i].get<double>();
		}

		return transform;
	}
}