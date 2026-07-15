#pragma once

#include <string>
#include <string_view>
#include <unordered_set>

#include "core/Assets.hpp"
#include "graphics/ShaderLoader.hpp"

namespace graphics::shader
{

[[nodiscard]] std::string preprocess(const core::Asset<Shader>& shader,
	core::Assets<ShaderLoader>& assets,
	const std::unordered_set<std::string>& defines = {});

} // namespace graphics::shader