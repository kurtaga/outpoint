#pragma once

#include <filesystem>
#include <string>
#include <unordered_set>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"


namespace renderer
{
	// TODO: introduce <> for engine-defined includes.
	// For that you need to figure out where to have engine shaders and user-defined ones.
	class Shader
	{
	public:
		using Stage = wgpu::ShaderStage;

		Shader(Device& device, Stage stage, const std::filesystem::path path, const std::string& entry);
		
		~Shader() = default;

		// Getters
		Stage stage() { return stage_; }
		std::string& entry() { return entry_; }
		wgpu::ShaderModule& module() { return module_; }

	private:
		std::string read(const std::filesystem::path& path);

		std::string preprocess(const std::filesystem::path currentPath,
			const std::string& source, std::unordered_set<std::string>& includeStack,
			std::unordered_set<std::string>& includedFiles);

		void compile(const std::string& source);

		Device& device_;
		Stage stage_;
		wgpu::ShaderModule module_;
		std::filesystem::path path_;
		std::string entry_;
		std::string label_;
	};
}