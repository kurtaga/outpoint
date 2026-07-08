#pragma once

#include <string>
#include <string_view>

namespace core
{

class FileSystem;

}

namespace graphics::wgsl
{

[[nodiscard]] std::string preprocess(std::string_view uri,
	const core::FileSystem& fileSystem);

} // namespace graphics::wgsl
