#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

// A shader module is compiled GPU code created from WGSL source.
// It can contain one or more entry points (functions marked with @vertex, @fragment,
// or @compute).
// The module itself doesn't know which entry points will be used - that's
// specified when creating a RenderPipeline or ComputePipeline.
// Non-owning view - caller must keep source alive during creation.
struct ShaderModuleDesc
{
	std::string_view source; // WGSL source code
	std::string_view label = {};
};

// Utilities for loading and preprocessing shader files.
namespace shader
{

// Load a shader file and resolve #include directives.
// Supports relative includes: #include "lighting/pbr.wgsl".
// Detects circular includes and skips duplicate includes.
// Usage:
// auto source = shader::load("assets/shaders/mesh.wgsl");
// auto module = device.createShaderModule({ source, "MeshShader" });
std::string load(const std::filesystem::path& path);

// Preprocess source with #include resolution.
// Use when you already have source but need to resolve includes.
// basePath: used to resolve relative include paths.
std::string preprocess(const std::filesystem::path& basePath, const std::string& source);

} // namespace shader

// Thin wrapper around wgpu::ShaderModule.
// Created via Device::createShaderModule().
class ShaderModule
{
public:
	ShaderModule() = default;
	ShaderModule(wgpu::ShaderModule handle, std::string label);
	~ShaderModule();

	// Non-copyable (wraps GPU resource handle).
	ShaderModule(const ShaderModule& other) = delete;
	ShaderModule& operator=(const ShaderModule& other) = delete;

	// Moveable.
	ShaderModule(ShaderModule&& other) noexcept;
	ShaderModule& operator=(ShaderModule&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(module_); }

	// Getters
	[[nodiscard]] wgpu::ShaderModule& handle() { return module_; }
	[[nodiscard]] const wgpu::ShaderModule& handle() const { return module_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::ShaderModule module_;
	std::string label_;
};

} // namespace renderer
