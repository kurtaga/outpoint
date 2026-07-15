#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Assert.hpp"
#include "core/FileSystem.hpp"
#include "core/Log.hpp"

namespace graphics
{

struct Shader
{
	std::string uri;
	std::string source;
};

struct ShaderLoader
{
	using result_type = Shader;

	const core::FileSystem& fileSystem;

	result_type operator()(std::string_view uri) const
	{
		OP_LOG_DEBUG("reading shader source '{}'", uri);

		const std::optional<std::vector<std::byte>> bytes =
			fileSystem.readBytes(uri);

		OP_CHECK(bytes.has_value() && "Failed to read shader source");

		return Shader{
			.uri = std::string(uri),
			.source = std::string(
				reinterpret_cast<const char*>(bytes->data()), bytes->size()),
		};
	}
};

} // namespace graphics