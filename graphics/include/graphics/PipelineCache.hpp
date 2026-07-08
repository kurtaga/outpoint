#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Cache.hpp"
#include "graphics/Descriptors.hpp"

namespace graphics
{

class Device;

// TODO: labels probably should not be part of the key or even set,
// but rather completely ignored or auto-generated somehow.
// Because cached objects get reused, so labels are not guaranteed to be
// actually used and it might cause confusion.

struct ShaderModuleKey
{
	std::string_view label;
	std::string code;
	size_t hash = 0;
};

struct ShaderModuleLoader
{
	using result_type = wgpu::ShaderModule;

	[[nodiscard]] result_type operator()(
		const ShaderModuleKey& key, Device& device) const;
};

struct BindGroupLayoutLoader
{
	using result_type = wgpu::BindGroupLayout;

	[[nodiscard]] result_type operator()(
		const BindGroupLayoutDescriptor& descriptor, Device& device) const;
};

struct PipelineLayoutKey
{
	std::vector<core::Cached<wgpu::BindGroupLayout>> cachedLayouts;
};

struct PipelineLayoutLoader
{
	using result_type = wgpu::PipelineLayout;

	[[nodiscard]] result_type operator()(
		const PipelineLayoutKey& key, Device& device) const;
};

struct ColorTargetState
{
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	std::optional<wgpu::BlendState> blend;
	wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
};

template<typename Layout, typename Shader>
struct BasicRenderPipelineKey
{
	std::string_view label;

	Layout layout;

	Shader vertexShader;
	std::string_view vertexEntryPoint;
	// TODO: currently only supporting one vertex buffer.
	wgpu::VertexStepMode vertexStepMode = wgpu::VertexStepMode::Vertex;
	uint64_t vertexBufferStride = 0;
	std::vector<wgpu::VertexAttribute> vertexAttributes;
	std::vector<wgpu::ConstantEntry> vertexConstants;

	Shader fragmentShader;
	std::string_view fragmentEntryPoint;
	std::vector<ColorTargetState> colorTargetStates;
	std::vector<wgpu::ConstantEntry> fragmentConstants;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<wgpu::DepthStencilState> depthStencilState;

	uint32_t sampleCount = 1;
};

using RenderPipelineKeyDescriptor = BasicRenderPipelineKey<
	std::vector<BindGroupLayoutDescriptor>,
	ShaderModuleKey>;

using RenderPipelineKey = BasicRenderPipelineKey<
	core::Cached<wgpu::PipelineLayout>,
	core::Cached<wgpu::ShaderModule>>;

struct RenderPipelineLoader
{
	using result_type = wgpu::RenderPipeline;

	[[nodiscard]] result_type operator()(
		const RenderPipelineKey& key, Device& device) const;
};

template<typename Layout, typename Shader>
struct BasicComputePipelineKey
{
	std::string_view label;

	Layout layout;

	Shader shader;
	std::string_view entryPoint;
	std::vector<wgpu::ConstantEntry> constants;
};

using ComputePipelineKeyDescriptor = BasicComputePipelineKey<
	std::vector<BindGroupLayoutDescriptor>,
	ShaderModuleKey>;

using ComputePipelineKey = BasicComputePipelineKey<
	core::Cached<wgpu::PipelineLayout>,
	core::Cached<wgpu::ShaderModule>>;

struct ComputePipelineLoader
{
	using result_type = wgpu::ComputePipeline;

	[[nodiscard]] result_type operator()(
		const ComputePipelineKey& key, Device& device) const;
};

class PipelineCache
{
public:
	explicit PipelineCache(Device& device);

	[[nodiscard]] const core::Cached<wgpu::BindGroupLayout>& load(
		const BindGroupLayoutDescriptor& descriptor);

	[[nodiscard]] core::Cached<wgpu::RenderPipeline> load(
		const RenderPipelineKeyDescriptor& keyDescriptor);

	[[nodiscard]] core::Cached<wgpu::ComputePipeline> load(
		const ComputePipelineKeyDescriptor& keyDescriptor);

private:
	[[nodiscard]] core::Cached<wgpu::PipelineLayout> load(
		const PipelineLayoutKey& key);

	[[nodiscard]] core::Cached<wgpu::ShaderModule> load(
		const ShaderModuleKey& key);

	Device& device_;

	core::Cache<ShaderModuleLoader> shaderModuleCache_;
	core::Cache<BindGroupLayoutLoader> bindGroupLayoutCache_;
	core::Cache<PipelineLayoutLoader> pipelineLayoutCache_;
	core::Cache<RenderPipelineLoader> renderPipelineCache_;
	core::Cache<ComputePipelineLoader> computePipelineCache_;
};

} // namespace graphics

template<>
struct std::hash<graphics::ShaderModuleKey>
{
	std::size_t operator()(const graphics::ShaderModuleKey& key) const;
};

template<>
struct std::hash<graphics::BindGroupLayoutDescriptor>
{
	std::size_t operator()(
		const graphics::BindGroupLayoutDescriptor& descriptor) const;
};

template<>
struct std::hash<graphics::PipelineLayoutKey>
{
	std::size_t operator()(const graphics::PipelineLayoutKey& key) const;
};

template<>
struct std::hash<graphics::RenderPipelineKey>
{
	std::size_t operator()(const graphics::RenderPipelineKey& key) const;
};

template<>
struct std::hash<graphics::ComputePipelineKey>
{
	std::size_t operator()(const graphics::ComputePipelineKey& key) const;
};