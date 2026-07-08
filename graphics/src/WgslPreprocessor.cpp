#include "graphics/WgslPreprocessor.hpp"

#include <cctype>
#include <cstddef>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "core/Assert.hpp"
#include "core/FileSystem.hpp"
#include "core/Log.hpp"

namespace graphics::wgsl
{

namespace // anonymous
{

std::string left_trim(const std::string& s)
{
	size_t i = 0;
	while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])))
	{
		i++;
	}
	return s.substr(i);
}

std::string read_source(std::string_view uri,
	const core::FileSystem& fileSystem)
{
	OP_LOG_DEBUG("reading shader '{}'", uri);

	const std::optional<std::vector<std::byte>> bytes =
		fileSystem.readBytes(uri);
	OP_CHECK(bytes.has_value() && "Failed to read shader");

	return std::string(reinterpret_cast<const char*>(bytes->data()),
		bytes->size());
}

// Reads the shader at "uri" and inlines its #includes recursively.
// "activeFiles" are shaders currently open (for cycle detection).
// "includedFiles" are shaders already pulled in (for deduplication).
std::string inline_includes(std::string_view uri,
	const core::FileSystem& fileSystem,
	std::unordered_set<std::string>& activeFiles,
	std::unordered_set<std::string>& includedFiles)
{
	const std::string key(uri);

	OP_CHECK(!activeFiles.contains(key) && "Circular shader include");

	if (includedFiles.contains(key))
	{
		return {}; // skip, already included
	}

	activeFiles.insert(key);
	includedFiles.insert(key);

	std::stringstream input{ read_source(uri, fileSystem) };
	std::stringstream output;

	std::string line;
	while (std::getline(input, line))
	{
		const std::string trimmed = left_trim(line);

		if (trimmed.rfind("#include", 0) == 0)
		{
			const size_t first = trimmed.find('"');
			const size_t second = trimmed.find('"', first + 1);

			OP_CHECK(first != std::string::npos &&
				second != std::string::npos &&
				"Malformed #include directive in shader");

			const std::string includeUri =
				trimmed.substr(first + 1, second - first - 1);

			output << inline_includes(includeUri, fileSystem, activeFiles,
				includedFiles) << "\n";
		}
		else
		{
			output << line << "\n";
		}
	}

	activeFiles.erase(key);

	return output.str();
}

} // anonymous namespace

std::string preprocess(std::string_view uri, const core::FileSystem& fileSystem)
{
	std::unordered_set<std::string> activeFiles;
	std::unordered_set<std::string> includedFiles;

	return inline_includes(uri, fileSystem, activeFiles, includedFiles);
}

} // namespace graphics::wgsl
