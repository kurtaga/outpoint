#pragma once

#include <filesystem>

#include "rrc/Representation.hpp"

namespace resources
{
	struct LasFile : rrc::Representation
	{
		LasFile(std::filesystem::path p)
			: path(std::move(p))
		{
		}

		std::filesystem::path path;

		const char* name() const override { return "LasFile"; }
	};
}