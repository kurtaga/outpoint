#pragma once

#include <string>
#include <vector>
#include <optional>
#include <array>
#include <variant>

namespace tiles
{
	struct BoundingVolumeBox
	{
		std::array<double, 12> values;
	};

	using BoundingVolume = std::variant<BoundingVolumeBox>;

	// Refinement strategy
	enum class Refinement : uint8_t
	{
		Add,
		Replace
	};

	struct Content
	{
		std::optional<BoundingVolume> boundingVolume;

		std::string uri;

		std::optional<int64_t> group;
	};

	struct Tile
	{
		BoundingVolume boundingVolume;

		double geometricError = 0.0;

		std::array<double, 16> transform = {
			1, 0, 0, 0,
			0, 1, 0, 0,
			0, 0, 1, 0,
			0, 0, 0, 1
		};

		Refinement refinement = Refinement::Add;

		std::vector<Content> contents;

		std::vector<Tile> children;
	};
}