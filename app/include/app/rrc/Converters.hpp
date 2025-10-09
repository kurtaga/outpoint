#pragma once

#include "core/LasReader.hpp"
#include "core/PlyReader.hpp"
#include "core/SplatReader.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/BufferPage.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
	inline void convert(const Vector<Point>& from, Segment& to,
		renderer::Allocator& allocator, renderer::BufferCache& bufferCache)
	{
		const size_t count = from.data.size();
		const size_t bytes = count * sizeof(Point);

		std::cout << "converting now" << std::endl;
		if (!to.segment->valid())
		{
			std::cout << "ac now" << std::endl;

			to.segment = bufferCache.allocate(renderer::BufferUsage::Vertex, bytes);
			to.count = count;
		}
		/*if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(bytes, to.usage);
			to.count = count;
		}*/

		allocator.writeBuffer(to.segment->buffer(), from.data.data(), to.segment->offset, to.segment->size);
	}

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

		allocator.writeBuffer(to.buffer, &from.data, 0, bytes);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const Buffer<Usage>& from, Matrix& to,
		renderer::Allocator& allocator)
	{
		glm::mat4 data;
		allocator.readBuffer(from.buffer, data, 0, from.buffer.size());
		to.data = data;
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const CameraState& from, Buffer<Usage>& to, renderer::Allocator& allocator)
	{
		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(sizeof(CameraState), to.usage);
		}

		allocator.writeBuffer(to.buffer, &from, 0, sizeof(CameraState));
	}

	inline void convert(const File<Las>& from, Vector<Point>& to,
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
			glm::vec3 position = {
				positions[3 * i + 0],
				positions[3 * i + 1],
				positions[3 * i + 2]
			};

			uint32_t packedColor = core::pack_rgba8(
				core::u16_to_u8(r[i]),
				core::u16_to_u8(g[i]),
				core::u16_to_u8(b[i]),
				core::u16_to_u8(a[i])
			);

			to.data.emplace_back(Point { position , packedColor });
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

		allocator.writeBuffer(to.buffer, from.data.data(), 0, bytes);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(ArrayBuffer<Usage>& from, Vector<Point>& to,
		renderer::Allocator& allocator)
	{
		allocator.readBuffer(from.buffer, to.data, 0, from.buffer.size());
	}

	constexpr float SH_C0 = 0.28209479177f;

	inline void convert(File<Ply>& from, Vector<Gaussian>& to,
		core::PlyReaderOptions opts = {})
	{
		size_t count;
		std::vector<float> positions;
		std::vector<float> scales;
		std::vector<float> rotations;
		std::vector<float> opacities;
		std::vector<float> sh_dc;
		std::vector<float> sh_rest;

		// In-place read
		core::PlyReader::read(from.path, opts, count,
			positions, scales, rotations, opacities, sh_dc, sh_rest);

		std::cout << "count = " << count << std::endl;

		to.data.clear();
		to.data.reserve(count);

		for (size_t i = 0; i < count; ++i)
		{
			Gaussian g{};

			// --- Position ---
			g.position = {
				positions[3 * i + 0],
				positions[3 * i + 1],
				positions[3 * i + 2]
			};

			// --- Scale (expf, since stored in log space) ---
			if (scales.size() >= (i + 1) * 3)
			{
				g.scale = {
					std::exp(scales[3 * i + 0]),
					std::exp(scales[3 * i + 1]),
					std::exp(scales[3 * i + 2])
				};
				//g.scale = { 0.025f, 0.01f, 0.01f };

			}
			else
			{
				//g.scale = { 0.51f, 0.51f, 0.51f };
			}

			// Rotation (normalize quaternion)
			if (rotations.size() >= (i + 1) * 4)
			{
				g.rotation = {
					rotations[4 * i + 3],
					rotations[4 * i + 0],
					rotations[4 * i + 1], // WHAT THE FUCK IS GOING ON HERE
					rotations[4 * i + 2]
				};

				// Normalize quaternion
				/*float len = std::sqrt(
					g.rotation[0] * g.rotation[0] +
					g.rotation[1] * g.rotation[1] +
					g.rotation[2] * g.rotation[2] +
					g.rotation[3] * g.rotation[3]);
				if (len > 0.f) {
					for (int k = 0; k < 4; ++k) g.rotation[k] /= len;
				}*/

				//// Hemisphere fix: flip so the largest-magnitude component is positive
				//int largest = 0;
				//for (int k = 1; k < 4; ++k) {
				//	if (std::fabs(g.rotation[k]) > std::fabs(g.rotation[largest]))
				//		largest = k;
				//}
				//if (g.rotation[largest] < 0.f) {
				//	for (int k = 0; k < 4; ++k) g.rotation[k] = -g.rotation[k];
				//}
			}
			/*else
			{
				g.rotation = { 0.f, 0.f, 0.f, 1.f };
			}*/

			// --- Opacity (sigmoid) ---
			float alpha = 1.0f;
			if (!opacities.empty())
			{
				alpha = 1.f / (1.f + std::exp(-opacities[i]));
			}
			g.opacity = alpha;

			// --- SH Color (f_dc_0..2 -> RGB) ---
			if (sh_dc.size() >= (i + 1) * 3)
			{
				float r_lin = sh_dc[3 * i + 0] * SH_C0 + 0.5f;
				float g_lin = sh_dc[3 * i + 1] * SH_C0 + 0.5f;
				float b_lin = sh_dc[3 * i + 2] * SH_C0 + 0.5f;

				auto to_u8 = [](float x) -> uint8_t {
					return static_cast<uint8_t>(std::clamp(x * 255.f, 0.f, 255.f));
					};

				uint8_t r = to_u8(r_lin);
				uint8_t gcol = to_u8(g_lin);
				uint8_t b = to_u8(b_lin);
				uint8_t a = static_cast<uint8_t>(std::clamp(alpha * 255.f, 0.f, 255.f));

				g.sh_dc = core::pack_rgba8(r, gcol, b, a);
				//g.sh_dc = core::pack_rgba8(0, 0, 0, 255);
			}
			else
			{
				g.sh_dc = core::pack_rgba8(255, 255, 255, 255);
			}

			/*if (std::abs(g.position.x) <= 50.5f &&
				std::abs(g.position.y) <= 40.5f &&
				std::abs(g.position.z) <= 50.5f)
			{
			}*/
			to.data.push_back(std::move(g));
		}

		// Debug: print first 10 gaussians
	/*	for (size_t i = 0; i < std::min(count, size_t(10)); ++i)
		{
			const auto& g = to.data[i];
			std::cout << "Gaussian " << i
				<< " pos(" << g.position[0] << "," << g.position[1] << "," << g.position[2] << ")"
				<< " scale(" << g.scale[0] << "," << g.scale[1] << "," << g.scale[2] << ")"
				<< " opacity=" << g.opacity
				<< " color=0x" << std::hex << g.sh_dc << std::dec
				<< std::endl;
		}*/
	}


	inline void convert(File<Splat>& from, Vector<Gaussian>& to,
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

		allocator.writeBuffer(to.gaussiansBuffer, from.data.data(), 0, gaussiansBytes);
		allocator.writeBuffer(to.indicesBuffer, indices.data(), 0, indicesBytes);
		allocator.writeBuffer(to.depthsBuffer, depths.data(), 0, depthsBytes);
	}
}