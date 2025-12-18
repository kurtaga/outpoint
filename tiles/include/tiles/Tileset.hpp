#pragma once

#include <string>
#include <vector>

#include "tiles/Tile.hpp"

namespace tiles
{
	struct Tileset
	{
		double geometricError = 0.0;

		Tile root;

		// What extensions does the tileset use
		// Fail if an unsupported extension is encountered
		std::vector<std::string> extensions;
	};
}