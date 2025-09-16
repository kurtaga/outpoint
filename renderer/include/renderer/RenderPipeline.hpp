#pragma once

#include <vector>
#include <optional>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Pipeline.hpp"

namespace renderer
{
	class Device;

	enum class BlendMode
	{
		None, // Doesn't multiple RGB with alpha (opaque)
		Blend, // Multiplies RGB with alpha
		Premultiplied, // RGB is multiplied with alpha in the shader
	};

	struct ColorTargetDesc
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
		wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
		BlendMode blendMode = BlendMode::None;

		bool operator==(const ColorTargetDesc& o) const
		{
			return format == o.format &&
				writeMask == o.writeMask &&
				blendMode == o.blendMode;
		}
	};

	struct DepthTargetDesc
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
		wgpu::CompareFunction compare = wgpu::CompareFunction::Less;
		bool write = true;

		bool operator==(const DepthTargetDesc& o) const
		{
			return format == o.format &&
				compare == o.compare &&
				write == o.write;
		}

	};

	struct VertexLayoutDesc
	{
		std::vector<wgpu::VertexAttribute> attributes;
		uint64_t stride = 0;
		wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;

		bool operator==(const VertexLayoutDesc& o) const
		{
			if (attributes.size() != o.attributes.size() || stride != o.stride || stepMode != o.stepMode)
			{
				return false;
			}

			for (size_t i = 0; i < o.attributes.size(); ++i)
			{
				auto const& a = attributes[i];
				auto const& b = o.attributes[i];
				if (a.format != b.format || a.offset != b.offset || a.shaderLocation != b.shaderLocation)
				{
					return false;
				}
			}

			return true;
		}
	};

	struct RenderPipelineDesc : public PipelineDesc
	{
		// Shaders
		ShaderDesc vertexShader;
		ShaderDesc fragmentShader;

		// Vertex layout
		std::vector<VertexLayoutDesc> vertexLayouts;

		// Target states
		std::vector<ColorTargetDesc> colorTargets;
		std::optional<DepthTargetDesc> depthTarget;

		bool operator==(const RenderPipelineDesc& o) const
		{
			return bindGroupLayouts == o.bindGroupLayouts &&
				vertexShader == o.vertexShader &&
				fragmentShader == o.fragmentShader &&
				vertexLayouts == o.vertexLayouts &&
				colorTargets == o.colorTargets &&
				depthTarget == o.depthTarget;
		}
	};
}

namespace std
{
	template<> struct hash<renderer::ColorTargetDesc>
	{
		size_t operator()(renderer::ColorTargetDesc const& d) const noexcept
		{
			size_t h = 0;
			h ^= std::hash<int>()(static_cast<int>(d.format)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.writeMask)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.blendMode)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			return h;
		}
	};

	template<> struct hash<renderer::DepthTargetDesc>
	{
		size_t operator()(renderer::DepthTargetDesc const& d) const noexcept
		{
			size_t h = 0;
			h ^= std::hash<int>()(static_cast<int>(d.format)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.compare)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<bool>()(d.write) + 0x9e3779b9 + (h << 6) + (h >> 2);
			return h;
		}
	};

	template<> struct hash<renderer::VertexLayoutDesc>
	{
		size_t operator()(renderer::VertexLayoutDesc const& d) const noexcept
		{
			size_t h = 0;
			h ^= std::hash<uint64_t>()(d.stride) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.stepMode)) + 0x9e3779b9 + (h << 6) + (h >> 2);

			for (auto const& a : d.attributes)
			{
				h ^= std::hash<int>()(static_cast<int>(a.format)) + 0x9e3779b9 + (h << 6) + (h >> 2);
				h ^= std::hash<uint64_t>()(a.offset) + 0x9e3779b9 + (h << 6) + (h >> 2);
				h ^= std::hash<uint32_t>()(a.shaderLocation) + 0x9e3779b9 + (h << 6) + (h >> 2);
			}
			return h;
		}
	};

	template<> struct hash<renderer::RenderPipelineDesc>
	{
		size_t operator()(renderer::RenderPipelineDesc const& d) const noexcept
		{
			size_t h = 0;

			// base PipelineDesc (bind group layouts)
			for (auto const& bgl : d.bindGroupLayouts)
			{
				h ^= std::hash<renderer::BindGroupLayoutDesc>()(bgl)
					+ 0x9e3779b9 + (h << 6) + (h >> 2);
			}

			// shaders
			h ^= std::hash<renderer::ShaderDesc>()(d.vertexShader) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<renderer::ShaderDesc>()(d.fragmentShader) + 0x9e3779b9 + (h << 6) + (h >> 2);

			// vertex layouts
			for (auto const& v : d.vertexLayouts)
			{
				h ^= std::hash<renderer::VertexLayoutDesc>()(v) + 0x9e3779b9 + (h << 6) + (h >> 2);
			}

			// color targets
			for (auto const& c : d.colorTargets)
			{
				h ^= std::hash<renderer::ColorTargetDesc>()(c) + 0x9e3779b9 + (h << 6) + (h >> 2);
			}

			// depth target (optional)
			if (d.depthTarget.has_value())
			{
				h ^= std::hash<renderer::DepthTargetDesc>()(d.depthTarget.value())
					+ 0x9e3779b9 + (h << 6) + (h >> 2);
			}

			return h;
		}
	};
}


namespace renderer
{
	class RenderPipeline : public Pipeline
	{
	public:
		RenderPipeline() = default;

		RenderPipeline(const RenderPipelineDesc& descriptor);

		RenderPipeline(const RenderPipelineDesc& descriptor, Device& device);

		void build(Device& device) override;

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override;

		// Getters
		RenderPipelineDesc& descriptor() { return descriptor_; }
		wgpu::RenderPipeline& handle() { return handle_; }


	private:
		RenderPipelineDesc descriptor_;
		wgpu::RenderPipeline handle_;
	};
}