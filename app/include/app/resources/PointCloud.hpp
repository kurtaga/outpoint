#pragma once

#include <filesystem>
#include <vector>
#include <any>

#include "rrc/Resource.hpp"
#include "core/Point.hpp"
#include "core/LasReader.hpp"
#include "core/Utils.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"

namespace app
{
	struct PointCloudFile
	{
		std::filesystem::path path;
	};

	struct PointCloudCpu
	{
		std::vector<core::Point> data;
	};

	struct PointCloudGpu
	{
		renderer::Buffer buffer;
		wgpu::BufferUsage usage =
			wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		size_t count = 0;
	};

	class PointCloud : public rrc::Resource<PointCloudFile, PointCloudCpu, PointCloudGpu>
	{
	public:

		// Aliases for easier access
		using File = PointCloudFile;
		using Cpu = PointCloudCpu;
		using Gpu = PointCloudGpu;

		PointCloud(std::filesystem::path path)
		{
			auto& file = create<PointCloudFile>();
			file.path = std::move(path);
		};

		std::size_t hash()
		{
			auto& file = get<PointCloudFile>();
			return std::hash<std::string>{}(file.path.string());
		}
	};
}

namespace rrc
{
	template<>
	struct ResourcePolicy<app::PointCloud>
	{
		using cache = Yes;
	};
}

namespace app
{
	inline void convert(const PointCloudFile& from, PointCloudCpu& to,
		core::LasReaderOptions opts = {})
	{
		std::vector<float> positions;
		std::vector<uint16_t> r, g, b, a;
		size_t count;

		// In-place read
		core::LasReader::read(from.path, opts, count, positions, r, g, b, a);

		to.data.reserve(count);

		for (int i = 0; i < count; i++)
		{
			uint32_t packedColor = core::pack_rgba8(
				core::u16_to_u8(r[i]),
				core::u16_to_u8(g[i]),
				core::u16_to_u8(b[i]),
				core::u16_to_u8(a[i])
			);

			to.data.push_back({
				positions[3 * i + 0],
				positions[3 * i + 1],
				positions[3 * i + 2],
				packedColor
				});
		}
	}

	inline void convert(const PointCloudCpu& from, PointCloudGpu& to,
		renderer::Allocator& allocator)
	{
		const size_t count = from.data.size();
		const size_t bytes = count * sizeof(core::Point);

		if (!to.buffer)
		{
			// TODO: figure out how to handle these usages, should it be a parameter into convert?
			// What if it doesn't match with already created buffer's usage?
			// Maybe add BufferPolicy enum?
			to.buffer = allocator.createBuffer(bytes, to.usage);
			to.count = count;
		}

		allocator.writeBuffer(to.buffer, from.data.data(), bytes);
	}

	inline void convert(const PointCloudGpu& from, PointCloudCpu& to,
		renderer::Allocator& allocator)
	{
		allocator.readBuffer(from.buffer, to.data);
	}
}