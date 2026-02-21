#include "renderer/ShaderModule.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace renderer
{

namespace shader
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

std::string read_file(const std::filesystem::path& path)
{
	std::ifstream file(path);
	if (!file.is_open())
	{
		throw std::runtime_error("Failed to open shader file: " + path.string());
	}

	return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

// Recursive preprocessor for #include directives.
// includeStack: currently processing files (for cycle detection).
// includedFiles: all files already included (for deduplication).
std::string preprocess_impl(const std::filesystem::path& currentPath,
	const std::string& source, std::unordered_set<std::string>& includeStack,
	std::unordered_set<std::string>& includedFiles)
{
	std::stringstream input{ source };
	std::stringstream output;

	// Normalize path for consistent comparison.
	const std::string key = std::filesystem::weakly_canonical(currentPath).string();

	if (includeStack.count(key))
	{
		throw std::runtime_error("Circular shader include detected: " + key);
	}

	if (includedFiles.count(key))
	{
		return ""; // already included, skip.
	}

	includeStack.insert(key);
	includedFiles.insert(key);

	std::string line;
	while (std::getline(input, line))
	{
		std::string trimmed = left_trim(line);

		if (trimmed.rfind("#include", 0) == 0)
		{
			size_t firstQuote = trimmed.find('"');
			// Start searching for second quote only after the first.
			size_t secondQuote = trimmed.find('"', firstQuote + 1);

			if (firstQuote == std::string::npos || secondQuote == std::string::npos)
			{
				throw std::runtime_error(
					"Malformed #include in shader: " + currentPath.string() +
					" on line: " + line);
			}

			std::string includeName = trimmed.substr(firstQuote + 1,
				secondQuote - firstQuote - 1);

			// Resolve include path.
			// std::filesystem::path operator/ has special behavior:
			// - if includeName is relative, we get: <currentDir>/<includeName>,
			// - if includeName is absolute, it overrides the left side and 
			//   we keep the absolute path.
			std::filesystem::path includePath = currentPath.parent_path() / includeName;

			std::string includeSource = read_file(includePath);
			includeSource = preprocess_impl(includePath, includeSource, includeStack, includedFiles);

			output << includeSource << "\n";
		}
		else
		{
			output << line << "\n";
		}
	}

	includeStack.erase(key);

	return output.str();
}

} // anonymous namespace

std::string load(const std::filesystem::path& path)
{
	std::string source = read_file(path);

	return preprocess(path, source);
}

std::string preprocess(const std::filesystem::path& basePath, const std::string& source)
{
	std::unordered_set<std::string> includeStack;
	std::unordered_set<std::string> includedFiles;

	return preprocess_impl(basePath, source, includeStack, includedFiles);
}

} // namespace shader

ShaderModule::ShaderModule(wgpu::ShaderModule handle, std::string label)
	: module_(std::move(handle)), label_(std::move(label))
{
}

ShaderModule::~ShaderModule()
{
	module_ = nullptr;
}

ShaderModule::ShaderModule(ShaderModule&& other) noexcept
	: module_(std::move(other.module_)), label_(std::move(other.label_))
{
	other.module_ = nullptr;
}

ShaderModule& ShaderModule::operator=(ShaderModule&& other) noexcept
{
	if (this != &other)
	{
		module_ = std::move(other.module_);
		label_ = std::move(other.label_);
		other.module_ = nullptr;
	}

	return *this;
}

} // namespace renderer
