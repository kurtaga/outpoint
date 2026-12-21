#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <unordered_set>

#include "graphics/ShaderSource.hpp"

namespace graphics::shader_source
{

void walk_includes(const std::string& uri,
	const std::function<std::string_view(const std::string& uri)>& readFn);

[[nodiscard]] std::string preprocess(const std::string& uri,
	const ShaderSources& shaderSources,
	const std::unordered_set<std::string>& defines = {});

} // namespace graphics::shader_source
