#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Cache.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/ShaderSource.hpp"

namespace graphics
{

class Device;

// TODO: labels probably should not be part of the key or even set,
// but rather completely ignored or auto-generated somehow.
// Because cached objects get reused, so labels are not guaranteed to be
// actually used and it might cause confusion.

struct ShaderModuleKey
{
	std::string uri;
	std::unordered_set<std::string> defines;
};

struct ShaderModuleLoader
{
	using Result = wgpu::ShaderModule;

	[[nodiscard]] Result operator()(const ShaderModuleKey& key, Device& device,
		const ShaderSources& shaderSources) const;
};

struct BindGroupLayoutLoader
{
	using Result = wgpu::BindGroupLayout;

	[[nodiscard]] Result operator()(
		const BindGroupLayoutDescriptor& descriptor, Device& device) const;
};

struct PipelineLayoutKey
{
	std::vector<core::Cached<wgpu::BindGroupLayout>> cachedLayouts;
};

struct PipelineLayoutLoader
{
	using Result = wgpu::PipelineLayout;

	[[nodiscard]] Result operator()(
		const PipelineLayoutKey& key, Device& device) const;
};

using RenderPipelineKeyDescriptor =
	BasicRenderPipelineDescriptor<std::vector<BindGroupLayoutDescriptor>,
		ShaderModuleKey>;

using RenderPipelineKey =
	BasicRenderPipelineDescriptor<core::Cached<wgpu::PipelineLayout>,
		core::Cached<wgpu::ShaderModule>>;

struct RenderPipelineLoader
{
	using Result = wgpu::RenderPipeline;

	[[nodiscard]] Result operator()(
		const RenderPipelineKey& key, Device& device) const;
};

using ComputePipelineKeyDescriptor =
	BasicComputePipelineDescriptor<std::vector<BindGroupLayoutDescriptor>,
		ShaderModuleKey>;

using ComputePipelineKey =
	BasicComputePipelineDescriptor<core::Cached<wgpu::PipelineLayout>,
		core::Cached<wgpu::ShaderModule>>;

struct ComputePipelineLoader
{
	using Result = wgpu::ComputePipeline;

	[[nodiscard]] Result operator()(
		const ComputePipelineKey& key, Device& device) const;
};

// TODO: PipelineCache became sort of a god object.
// It could possibly be more integrated into engine module
// and ecs architecture. Just for example, shader sources could be
// main world entities, extract uses thread pool to preprocess and compile them
// and puts the shader module into render world.
class PipelineCache
{
public:
	PipelineCache(Device& device);

	// Add or replace existing shader source for given uri.
	// All sources should be just read from the disk beforehand,
	// but not preprocessed. Loading a ShaderModule does preprocessing.
	// Take shader source by value, as we store it.
	// TODO: stick to one convention about sink parameters and stick to it, see:
	// https://stackoverflow.com/questions/61597860/taking-sink-parameters-by-rvalue-reference-instead-of-by-value-to-enforce-perfor
	// and
	// https://dzone.com/articles/c-sink-parameter-passing.
	void setShaderSource(std::string uri, ShaderSource shaderSource);

	// TODO: void removeShaderSource();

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

	ShaderSources shaderSources_;
	core::Cache<ShaderModuleLoader> shaderModuleCache_;
	core::Cache<BindGroupLayoutLoader> bindGroupLayoutCache_;
	core::Cache<PipelineLayoutLoader> pipelineLayoutCache_;
	core::Cache<RenderPipelineLoader> renderPipelineCache_;
	core::Cache<ComputePipelineLoader> computePipelineCache_;
};

} // namespace graphics

namespace core
{

template<>
struct Hasher<graphics::ShaderModuleKey>
{
	std::uint64_t operator()(const graphics::ShaderModuleKey& key) const;
};

template<>
struct Hasher<graphics::BindGroupLayoutDescriptor>
{
	std::uint64_t operator()(
		const graphics::BindGroupLayoutDescriptor& descriptor) const;
};

template<>
struct Hasher<graphics::PipelineLayoutKey>
{
	std::uint64_t operator()(const graphics::PipelineLayoutKey& key) const;
};

template<>
struct Hasher<graphics::RenderPipelineKey>
{
	std::uint64_t operator()(const graphics::RenderPipelineKey& key) const;
};

template<>
struct Hasher<graphics::ComputePipelineKey>
{
	std::uint64_t operator()(const graphics::ComputePipelineKey& key) const;
};

} // namespace core
