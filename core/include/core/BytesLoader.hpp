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
	using result_type = std::vector<std::byte>;

	FileSystem* fileSystem;

	result_type operator()(std::string_view uri) const
	{
		std::optional<result_type> bytes = fileSystem->readBytes(uri);

		OP_CHECK(bytes.has_value() && "asset not found");

		return std::move(*bytes);
	}
};

} // namespace core