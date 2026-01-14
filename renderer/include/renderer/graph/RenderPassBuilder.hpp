#pragma once

#include <webgpu/webgpu_cpp.h>

#include <string>
#include <filesystem>

#include "core/Utils.hpp"
#include "renderer/graph/RenderPass.hpp"
#include "renderer/RenderPipeline.hpp"

namespace renderer
{
	class RenderPassBuilder
	{
	public:
		explicit RenderPassBuilder(std::string name)
			: name_(std::move(name))
		{
		}

		RenderPassBuilder& vertexShader(std::filesystem::path path, std::string entry)
		{
			pipelineDesc_.vertexShader = { std::move(path), std::move(entry) };

			return *this;
		}

		RenderPassBuilder& fragmentShader(std::filesystem::path path, std::string entry)
		{
			pipelineDesc_.fragmentShader = { std::move(path), std::move(entry) };

			return *this;
		}

		RenderPassBuilder& layout(uint32_t groupIndex, uint32_t index,
			wgpu::ShaderStage stage, wgpu::BufferBindingType type,
			bool isDynamic = false)
		{
			core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

			if (isDynamic)
			{
				std::monostate;
			}
			auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

			BindGroupLayoutEntry entry{};
			entry.index = index;
			entry.visibility = stage;
			entry.desc = BufferEntryDesc{ type, isDynamic };

			bindGroupLayout.entries.push_back(entry);

			return *this;
		}

		RenderPassBuilder& layout(uint32_t groupIndex, uint32_t index,
			wgpu::ShaderStage stage, wgpu::TextureSampleType sampleType,
			wgpu::TextureViewDimension viewDimension = wgpu::TextureViewDimension::e2D,
			bool multisampled = false)
		{
			core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

			auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

			BindGroupLayoutEntry entry{};
			entry.index = index;
			entry.visibility = stage;
			entry.desc = TextureEntryDesc{ sampleType, viewDimension, multisampled };

			bindGroupLayout.entries.push_back(entry);

			return *this;
		}

		RenderPassBuilder& layout(uint32_t groupIndex, uint32_t index,
			wgpu::ShaderStage stage, wgpu::SamplerBindingType type)
		{
			core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

			auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

			BindGroupLayoutEntry entry{};
			entry.index = index;
			entry.visibility = stage;
			entry.desc = SamplerEntryDesc{ type };

			bindGroupLayout.entries.push_back(entry);

			return *this;
		}

		RenderPassBuilder& vertexBuffer(uint32_t bufferIndex, wgpu::VertexStepMode stepMode,
			uint64_t stride)
		{
			core::ensure_size(pipelineDesc_.vertexBufferLayouts, bufferIndex + 1);

			auto& vertexBufferLayout = pipelineDesc_.vertexBufferLayouts[bufferIndex];
			vertexBufferLayout.stride = stride;
			vertexBufferLayout.stepMode = stepMode;

			return *this;
		}

		RenderPassBuilder& vertexAttribute(uint32_t bufferIndex, uint32_t index,
			wgpu::VertexFormat format, uint64_t offset)
		{
			core::ensure_size(pipelineDesc_.vertexBufferLayouts, bufferIndex + 1);

			auto& vertexBufferLayout = pipelineDesc_.vertexBufferLayouts[bufferIndex];
			vertexBufferLayout.attributes.push_back({
				.format = format,
				.offset = offset,
				.shaderLocation = index
				});

			return *this;
		}

		RenderPassBuilder& colorTarget(uint32_t index, wgpu::TextureFormat format,
			wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All,
			BlendMode blendMode = BlendMode::None)
		{
			core::ensure_size(pipelineDesc_.colorTargets, index + 1);

			pipelineDesc_.colorTargets[index] = {
				.format = format,
				.writeMask = writeMask,
				.blendMode = blendMode
			};

			return *this;
		}

		RenderPassBuilder& depthTarget(wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus,
			wgpu::CompareFunction compare = wgpu::CompareFunction::Less,
			bool write = true)
		{
			pipelineDesc_.depthTarget = DepthTarget{
				.format = format,
				.compare = compare,
				.write = write
			};

			return *this;
		}

		RenderPassBuilder& rasterState(wgpu::PrimitiveTopology topology, wgpu::FrontFace frontFace,
			wgpu::CullMode cullMode = wgpu::CullMode::None)
		{
			pipelineDesc_.rasterState = RasterState{
				.topology = topology,
				.frontFace = frontFace,
				.cullMode = cullMode
			};

			return *this;
		}

		RenderPassBuilder& implement(RenderPass::Callback cb)
		{
			callback_ = std::move(cb);

			return *this;
		}

		RenderPass build() const
		{
			return RenderPass{ name_, pipelineDesc_, callback_ };
		}

	private:
		std::string name_;

		RenderPipelineDesc pipelineDesc_;
		
		RenderPass::Callback callback_;
	};
}