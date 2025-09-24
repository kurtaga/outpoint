#pragma once

#include <filesystem>

#include "rrc/Resource.hpp"
#include "core/Gaussian.hpp"
#include "core/SplatReader.hpp"
#include "core/Utils.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"

namespace app
{
	struct GaussianSplatFile
	{
		std::filesystem::path path;
	};

	struct GaussianSplatCpu
	{
		std::vector<core::Gaussian> data;
	};

	struct GaussianSplatGpu
	{
		renderer::Buffer gaussiansBuffer;
		renderer::Buffer indicesBuffer;
		renderer::Buffer depthsBuffer;
		wgpu::BufferUsage usage =
			wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		size_t count = 0;
		size_t countPow2 = 0;
	};

	// TODO: think about bind groups being in gpu representation
	class GaussianSplat : public rrc::Resource<GaussianSplatFile, GaussianSplatCpu, GaussianSplatGpu>
	{
	public:
		// Aliases for easier access
		using File = GaussianSplatFile;
		using Cpu = GaussianSplatCpu;
		using Gpu = GaussianSplatGpu;

		GaussianSplat(std::filesystem::path path)
		{
			auto& file = create<File>();
			file.path = std::move(path);
		};

		std::size_t hash()
		{
			auto& file = get<File>();
			return std::hash<std::string>{}(file.path.string());
		}
	};
}

namespace rrc
{
	template<>
	struct ResourcePolicy<app::GaussianSplat>
	{
		using cache = Yes;
	};
}

namespace app
{
	inline void convert(GaussianSplatFile& from, GaussianSplatCpu& to,
		core::SplatReaderOptions opts = {})
	{
		std::vector<core::Gaussian> gaussians;
		size_t count;

		// In-place read
		{
			core::SplatReader::read(from.path, opts, count, gaussians);
		}

		to.data = gaussians;
	}

	inline void convert(GaussianSplatCpu& from, GaussianSplatGpu& to,
		renderer::Allocator& allocator)
	{
		const size_t fromCount = from.data.size();

		const size_t countPow2 = core::next_power_of_2(fromCount);

		const size_t gaussiansBytes = fromCount * sizeof(core::Gaussian);
		const size_t indicesBytes = countPow2 * sizeof(uint32_t);
		const size_t depthsBytes = countPow2 * sizeof(float);

		std::vector<uint32_t> indices;
		indices.reserve(countPow2);
		for (size_t i = 0; i < countPow2; i++)
		{
			indices.push_back(i);
		}

		std::vector<float> depths;
		depths.resize(countPow2, 0.0f);

		if (!to.gaussiansBuffer)
		{
			to.countPow2 = countPow2;
			to.gaussiansBuffer = allocator.createBuffer(gaussiansBytes, to.usage);
			to.indicesBuffer = allocator.createBuffer(indicesBytes, to.usage);
			to.depthsBuffer = allocator.createBuffer(depthsBytes, to.usage);
		}

		allocator.writeBuffer(to.gaussiansBuffer, from.data.data(), gaussiansBytes);
		allocator.writeBuffer(to.indicesBuffer, indices.data(), indicesBytes);
		allocator.writeBuffer(to.depthsBuffer, depths.data(), depthsBytes);
	}
}