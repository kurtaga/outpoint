#pragma once

#include <filesystem>
#include <string>

#include <webgpu/webgpu_cpp.h>

#include "renderer/GpuDevice.hpp"

namespace renderer
{
	class Shader
	{
	public:
		using Stage = wgpu::ShaderStage;

		Shader(GpuDevice device, Stage stage, const std::filesystem::path path, const std::string& entry);
		~Shader() = default;

		std::string readSource(const std::filesystem::path& path);
		void compile(const std::string& source);

		// Getters
		Stage stage() { return stage_; }
		std::string& entry() { return entry_; }
		wgpu::ShaderModule& module() { return module_; }

	private:
		GpuDevice device_;
		Stage stage_;
		wgpu::ShaderModule module_;
		std::filesystem::path path_;
		std::string entry_;
		std::string label_;
	};
}