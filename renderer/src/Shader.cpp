#include "renderer/Shader.hpp"

#include <string>
#include <stdexcept>
#include <fstream>
#include <unordered_set>

#include "core/Utils.hpp"
#include "renderer/Device.hpp"

namespace renderer
{
	Shader::Shader(Device& device, Stage stage, const std::filesystem::path path,
		const std::string& entry)
		: device_(device), stage_(stage), path_(path), entry_(entry)
	{
		std::string source = read(path);

		// TODO: improve this preprocessing stuff
		std::unordered_set<std::string> includeStack;
		std::unordered_set<std::string> includedFiles;
		source = preprocess(path, source, includeStack, includedFiles);

		compile(source);
	}

	std::string Shader::read(const std::filesystem::path& path)
	{

		std::ifstream file(path);
		if (!file.is_open())
		{
			std::cout << path.string() << std::endl;
			throw std::runtime_error("Failed to open shader file: " + path.string());
		}
		return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
	}

	// Recursive preprocessor for #include directives
	std::string Shader::preprocess(const std::filesystem::path currentPath, 
		const std::string& source, std::unordered_set<std::string>& includeStack,
		std::unordered_set<std::string>& includedFiles)
	{
		std::stringstream input{ source };
		std::stringstream output;

		// Weakly canonical normalizes path (e.g. removes ".." and ".")
		// std::filesystem::canonical requires that the file exists in the filesystem
		// But we already check for existence in read()
		const std::string key = std::filesystem::weakly_canonical(currentPath).string();

		if (includeStack.count(key))
		{
			throw std::runtime_error("Circular shader include detected: " + key);
		}

		if (includedFiles.count(key))
		{
			return ""; // already included, skip
		}

		includeStack.insert(key);
		includedFiles.insert(key);

		std::string line;
		while (std::getline(input, line))
		{
			std::string trimmed = core::ltrim(line);

			if (trimmed.rfind("#include", 0) == 0)
			{
				size_t firstQuote = trimmed.find('"');
				size_t secondQuote = trimmed.find('"', firstQuote + 1);

				if (firstQuote == std::string::npos || secondQuote == std::string::npos)
				{
					throw std::runtime_error("Malformed #include in shader: " + currentPath.string() + " on line: " + line);
				}

				std::string includeName = trimmed.substr(firstQuote + 1,
					secondQuote - firstQuote - 1);

				// Operator / resolves relative paths correctly (e.g. "../lights/point_light.wgsl")
				std::filesystem::path includePath = currentPath.parent_path() / includeName;

				std::string includeSource = read(includePath);
				includeSource = preprocess(includePath, includeSource, includeStack, includedFiles);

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

	void Shader::compile(const std::string& source)
	{
		wgpu::ShaderModuleDescriptor desc = {};
		wgpu::ShaderModuleWGSLDescriptor wgslDesc = {};
		wgslDesc.sType = wgpu::SType::ShaderSourceWGSL;
		wgslDesc.code = source.c_str();
		desc.nextInChain = &wgslDesc;

		module_ = device_.handle().CreateShaderModule(&desc);

		if (!module_)
		{
			throw std::runtime_error("Failed to compile shader: " + path_.string());
		}

		std::cout << "Compiled shader: " << path_ << std::endl;
	}
}