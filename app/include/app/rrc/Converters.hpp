#pragma once

#include "core/LasReader.hpp"
#include "core/PlyReader.hpp"
#include "core/SplatReader.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/BufferPage.hpp"

#include "app/rrc/Representations.hpp"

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
	inline void convert(const CameraState& from, Buffer<Usage>& to,
		renderer::Allocator& allocator)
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

	static int t = 0;


	template <renderer::BufferUsage Usage>
	inline void convert(const Vector<Point>& from, VramArray<Usage>& to,
		renderer::Vram& vram)
	{
		const size_t count = from.data.size();
		const size_t bytes = count * sizeof(Point);

		if (!to.handle.isValid())
		{
			to.handle = vram.create(to.usage, from.data.size() * sizeof(Point));
			//std::cout << "Creating handle for first time\n";
			t++;
			std::cout << t << std::endl;
		}
		else if (to.handle.size != bytes)
		{
			vram.remove(to.handle);

			to.handle = vram.create(to.usage, from.data.size() * sizeof(Point));
			//std::cout << "Recreating handle due to size change\n";

		}

		//std::cout << "converting" << std::endl;
		vram.write(to.handle, from.data.data(), bytes);

		to.count = from.data.size();
	}

	template <renderer::BufferUsage Usage>
	inline void convert(VramArray<Usage>& from, Vector<Point>& to, renderer::Vram& vram)
	{
		if (!from.handle.isValid())
		{
			throw std::runtime_error("VramArray has no valid handle to read from.");
		}

		// Ensure the resource is actually resident
		if (!vram.isResident(from.handle))
		{
			throw std::runtime_error("Attempted to read from non-resident VRAM handle.");
		}

		// Read back GPU memory into CPU vector
		std::vector<Point> cpuData = vram.read<Point>(from.handle);

		to.data = std::move(cpuData);
	}
}