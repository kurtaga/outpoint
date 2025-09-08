#pragma once

#include <filesystem>

#include "rrc/Representation.hpp"

namespace rc
{
	struct LasFile : rrc::Representation
	{
		std::filesystem::path path;

		LasFile() = default;

		LasFile(std::filesystem::path p)
			: path(std::move(p))
		{
		}

		const char* name() const override { return "LasFile"; }
	};
}