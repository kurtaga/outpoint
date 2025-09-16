#pragma once

#include <string>
#include <cstdint>
#include <filesystem>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class Device;

	struct ShaderDesc
	{
		std::filesystem::path path;
		std::string entry;

		bool operator==(const ShaderDesc& o) const
		{
			return path == o.path &&
				entry == o.entry;
		}
	};

	struct BindGroupBindingDesc
	{
		uint32_t index;
		wgpu::ShaderStage visibility;
		wgpu::BufferBindingType type;
		bool dynamic;

		bool operator==(const BindGroupBindingDesc& o) const noexcept
		{
			return index == o.index &&
				visibility == o.visibility &&
				type == o.type &&
				dynamic == o.dynamic;
		}
	};

	struct BindGroupLayoutDesc
	{
		std::vector<BindGroupBindingDesc> bindings;

		bool operator==(const BindGroupLayoutDesc& o) const noexcept
		{
			return bindings == o.bindings;
		}
	};
}

namespace std
{
	template<> struct hash<renderer::ShaderDesc>
	{
		size_t operator()(const renderer::ShaderDesc& d) const noexcept
		{
			size_t h = 0;
			h ^= std::hash<std::string>()(d.entry) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<std::filesystem::path>()(d.path) + 0x9e3779b9 + (h << 6) + (h >> 2);
			return h;
		}
	};

	template<> struct hash<renderer::BindGroupBindingDesc>
	{
		size_t operator()(const renderer::BindGroupBindingDesc& d) const noexcept
		{
			size_t h = 0;
			h ^= std::hash<uint32_t>()(d.index) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.visibility)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int>()(static_cast<int>(d.type)) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<bool>()(d.dynamic) + 0x9e3779b9 + (h << 6) + (h >> 2);
			return h;
		}
	};

	template<> struct hash<renderer::BindGroupLayoutDesc>
	{
		size_t operator()(const renderer::BindGroupLayoutDesc& d) const noexcept
		{
			size_t h = 0;
			for (auto const& b : d.bindings)
			{
				h ^= std::hash<renderer::BindGroupBindingDesc>()(b) + 0x9e3779b9 + (h << 6) + (h >> 2);
			}
			return h;

		}
	};
}

namespace renderer
{
	struct PipelineDesc
	{
		std::vector<BindGroupLayoutDesc> bindGroupLayouts;

		bool operator==(PipelineDesc const& o) const noexcept
		{
			return bindGroupLayouts == o.bindGroupLayouts;
		}

		virtual ~PipelineDesc() = default;
	};

	// TODO: pipeline cache
	class Pipeline
	{
	public:
		virtual ~Pipeline() = default;

		virtual void build(Device& device) = 0;

		virtual wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const = 0;
	};
}