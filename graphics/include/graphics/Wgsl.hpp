#pragma once

#include <filesystem>
#include <string>

namespace graphics::wgsl
{

// Reads a .wgsl file and resolves its #includes into a single source string.
[[nodiscard]] std::string loadFromFile(const std::filesystem::path& path);

} // namespace graphics::wgsl
