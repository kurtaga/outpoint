#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include "core/Assert.hpp"
#include "core/FileSystem.hpp"

namespace core
{

// Generic asset loader.
struct BytesLoader
{
	using Result = std::vector<std::byte>;

	FileSystem* fileSystem;

	Result operator()(std::string_view uri) const
	{
		std::optional<Result> bytes = fileSystem->readBytes(uri);

		OP_CHECK(bytes.has_value() && "asset not found");

		return std::move(*bytes);
	}
};

} // namespace core
