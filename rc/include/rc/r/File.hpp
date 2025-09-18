#pragma once

#include <filesystem>

#include "rrc/Representation.hpp"

namespace rc
{
	// TODO: should there be one File representation, but then it is not clear
	// for conversions which type of file it is?

	enum class FileType
	{
		Las,
		Splat
	};

	template<FileType T>
	struct File : rrc::Representation
	{
		std::filesystem::path path;
		FileType type;

		File() = default;

		File(std::filesystem::path p)
			: path(std::move(p)), type(T)
		{
		}

		const char* name() const override { return "File"; }
	};

	using LasFile = File<FileType::Las>;
	using SplatFile = File<FileType::Splat>;
}