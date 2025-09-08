#pragma once

#include <filesystem>

#include "rrc/Representation.hpp"

namespace rc
{
	struct File : rrc::Representation
	{
		std::filesystem::path path;

		File() = default;

		File(std::filesystem::path p)
			: path(std::move(p))
		{
		}

		const char* name() const override { return "File"; }
	};
}