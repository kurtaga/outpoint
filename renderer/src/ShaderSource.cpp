#include "renderer/ShaderSource.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

#include "core/Assert.hpp"

namespace renderer::shader
{

namespace // anonymous
{

std::string left_trim(const std::string& s)
{
	size_t i = 0;
	while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])))
	{
		++i;
	}
	return s.substr(i);
}

std::string read_file(const std::filesystem::path& path)
{
	std::ifstream file(path);
	OP_CHECK(file.is_open() && "Failed to open shader file");

	return { std::istreambuf_iterator<char>(file),
		std::istreambuf_iterator<char>() };
}

// Reads `currentPath` and inlines its #includes recursively.
// "activeFiles" are files currently open (cycle detection).
// "includedFiles" are files already pulled in (#pragma once-style dedup).
std::string preprocess(const std::filesystem::path& currentPath,
	std::unordered_set<std::filesystem::path>& activeFiles,
	std::unordered_set<std::filesystem::path>& includedFiles)
{
	const std::filesystem::path key =
		std::filesystem::weakly_canonical(currentPath);

	OP_CHECK(!activeFiles.contains(key) && "Circular shader include");

	if (includedFiles.contains(key))
	{
		return {}; // skip, already included
	}

	activeFiles.insert(key);
	includedFiles.insert(key);

	std::stringstream input{ read_file(currentPath) };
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

			const std::string filename =
				trimmed.substr(first + 1, second - first - 1);
			const std::filesystem::path includePath =
				currentPath.parent_path() / filename;

			output << preprocess(includePath, activeFiles, includedFiles) << "\n";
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

ShaderSource loadFromFile(const std::filesystem::path& path)
{
	std::unordered_set<std::filesystem::path> activeFiles;
	std::unordered_set<std::filesystem::path> includedFiles;

	return ShaderSource{ preprocess(path, activeFiles, includedFiles) };
}

} // namespace renderer::shader
