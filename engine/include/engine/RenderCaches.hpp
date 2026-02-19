#pragma once

#include <memory>

#include <entt/entt.hpp>

#include "renderer/BindGroupLayout.hpp"
#include "renderer/ComputePipeline.hpp"
#include "renderer/Device.hpp"
#include "renderer/PipelineLayout.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/Sampler.hpp"
#include "renderer/ShaderModule.hpp"
#include "renderer/Texture.hpp"

namespace engine
{

	struct SamplerLoader
	{
		using result_type = std::shared_ptr<renderer::Sampler>;

		result_type operator()(renderer::Device& device,
			const renderer::SamplerDesc& desc) const
		{
			return std::make_shared<renderer::Sampler>(device.createSampler(desc));
		}
	};

	struct ShaderLoader
	{
		using result_type = std::shared_ptr<renderer::ShaderModule>;

		result_type operator()(renderer::Device& device,
			const renderer::ShaderModuleDesc& desc) const
		{
			return std::make_shared<renderer::ShaderModule>(
				device.createShaderModule(desc));
		}
	};

	struct BindGroupLayoutLoader
	{
		using result_type = std::shared_ptr<renderer::BindGroupLayout>;

		result_type operator()(renderer::Device& device,
			const renderer::BindGroupLayoutDesc& desc) const
		{
			return std::make_shared<renderer::BindGroupLayout>(
				device.createBindGroupLayout(desc));
		}
	};

	struct PipelineLayoutLoader
	{
		using result_type = std::shared_ptr<renderer::PipelineLayout>;

		result_type operator()(renderer::Device& device,
			const renderer::PipelineLayoutDesc& desc) const
		{
			return std::make_shared<renderer::PipelineLayout>(
				device.createPipelineLayout(desc));
		}
	};

	struct ComputePipelineLoader
	{
		using result_type = std::shared_ptr<renderer::ComputePipeline>;

		result_type operator()(renderer::Device& device,
			const renderer::ComputePipelineDesc& desc,
			const renderer::PipelineLayout& layout) const
		{
			return std::make_shared<renderer::ComputePipeline>(
				device.createComputePipeline(desc, &layout));
		}
	};

	struct RenderPipelineLoader
	{
		using result_type = std::shared_ptr<renderer::RenderPipeline>;

		result_type operator()(renderer::Device& device,
			const renderer::RenderPipelineDesc& desc,
			const renderer::PipelineLayout& layout) const
		{
			return std::make_shared<renderer::RenderPipeline>(
				device.createRenderPipeline(desc, &layout));
		}
	};

	struct TextureLoader
	{
		using result_type = std::shared_ptr<renderer::Texture>;

		result_type operator()(renderer::Device& device,
			const renderer::TextureDesc& desc) const
		{
			return std::make_shared<renderer::Texture>
				(device.createTexture(desc));
		}
	};

	using SamplerCache =
		entt::resource_cache<renderer::Sampler, SamplerLoader>;
	using ShaderCache =
		entt::resource_cache<renderer::ShaderModule, ShaderLoader>;
	using BindGroupLayoutCache =
		entt::resource_cache<renderer::BindGroupLayout, BindGroupLayoutLoader>;
	using PipelineLayoutCache =
		entt::resource_cache<renderer::PipelineLayout, PipelineLayoutLoader>;
	using ComputePipelineCache =
		entt::resource_cache<renderer::ComputePipeline, ComputePipelineLoader>;
	using RenderPipelineCache =
		entt::resource_cache<renderer::RenderPipeline, RenderPipelineLoader>;
	using TextureCache =
		entt::resource_cache<renderer::Texture, TextureLoader>;

} // namespace engine