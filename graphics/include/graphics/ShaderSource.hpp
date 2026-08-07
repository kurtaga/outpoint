#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/Assert.hpp"
#include "core/FileSystem.hpp"
#include "core/Log.hpp"

namespace graphics
{

struct ShaderSource
{
	std::string code;
};

struct ShaderSources
{
	std::unordered_map<std::string, ShaderSource> byUri;

	// nullptr if not loaded.
	// Lets the caller choose whether to assert or not.
	[[nodiscard]] const ShaderSource* find(const std::string& uri) const
	{
		const auto it = byUri.find(uri);

		return it != byUri.end() ? &it->second : nullptr;
	}

};

// TODO: should probably be moved to a separate ShaderSourceLoader.hpp file.
struct ShaderSourceLoader
{
	using Result = ShaderSource;

	const core::FileSystem& fileSystem;

	Result operator()(std::string_view uri) const
	{
		OP_LOG_DEBUG("reading shader source '{}'", uri);

		const std::optional<std::vector<std::byte>> bytes =
			fileSystem.readBytes(uri);

		OP_CHECK(bytes.has_value() && "Failed to read shader source");

		return ShaderSource{
			.code = std::string(
				reinterpret_cast<const char*>(bytes->data()), bytes->size()),
		};
	}
};

} // namespace graphics