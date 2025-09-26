#pragma once

#include "renderer/Allocator.hpp"
#include "core/LasReader.hpp"
#include "core/SplatReader.hpp"

#include "app/resources/Representations.hpp"

namespace app
{
	inline void convert(const Trs& from, Matrix& to)
	{
		to.data =
			glm::translate(glm::mat4(1.0f), from.translation) *
			glm::mat4_cast(from.rotation) *
			glm::scale(glm::mat4(1.0f), from.scale);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const Matrix& from, Buffer<Usage>& to,
		renderer::Allocator& allocator)
	{
		const size_t bytes = sizeof(glm::mat4);

		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(bytes, to.usage);
		}

		allocator.writeBuffer(to.buffer, &from.data, bytes);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const Buffer<Usage>& from, Matrix& to,
		renderer::Allocator& allocator)
	{
		glm::mat4 data;
		allocator.readBuffer(from.buffer, data);
		to.data = data;
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const CameraUniform& from, Buffer<Usage>& to, renderer::Allocator& allocator)
	{
		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(sizeof(CameraUniform), to.usage);
		}

		allocator.writeBuffer(to.buffer, &from, sizeof(CameraUniform));
	}

	inline void convert(const File& from, Vector<Point>& to,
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

	template <renderer::BufferUsage Usage>
	inline void convert(const Vector<Point>& from, ArrayBuffer<Usage>& to,
		renderer::Allocator& allocator)
	{
		const size_t count = from.data.size();
		const size_t bytes = count * sizeof(Point);

		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(bytes, to.usage);
			to.count = count;
		}

		allocator.writeBuffer(to.buffer, from.data.data(), bytes);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(ArrayBuffer<Usage>& from, Vector<Point>& to,
		renderer::Allocator& allocator)
	{
		allocator.readBuffer(from.buffer, to.data);
	}

	inline void convert(File& from, Vector<Gaussian>& to,
		core::SplatReaderOptions opts = {})
	{
		size_t count;
		std::vector<glm::vec3> positions;
		std::vector<glm::vec3> scales;
		std::vector<glm::quat> rotations;
		std::vector<uint32_t> colors;
		
		// In-place read
		core::SplatReader::read(from.path, opts, count,
			positions, scales, rotations, colors);
		
		to.data.clear();
		to.data.reserve(count);

		for (size_t i = 0; i < count; ++i)
		{
			Gaussian g{};
			g.position = positions[i];
			g.scale = scales[i];
			g.rotation = rotations[i];
			g.sh_dc = colors[i];
			g.opacity = 1.0f;
			to.data.push_back(g);
		}
	}

	inline void convert(Vector<Gaussian>& from, GaussianSplatGpu& to,
		renderer::Allocator& allocator)
	{
		const size_t fromCount = from.data.size();

		const size_t countPow2 = core::next_power_of_2(fromCount);

		const size_t gaussiansBytes = fromCount * sizeof(Gaussian);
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
			to.count = fromCount;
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