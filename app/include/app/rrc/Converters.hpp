#pragma once

#include "core/LasReader.hpp"
#include "core/PlyReader.hpp"
#include "core/SplatReader.hpp"
#include "core/Copc.hpp"
#include "renderer/Allocator.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
	inline void convert(const Trs& from, Matrix4& to)
	{
		to.data =
			glm::translate(glm::mat4(1.0f), from.translation) *
			glm::mat4_cast(from.rotation) *
			glm::scale(glm::mat4(1.0f), from.scale);
	}

	inline void convert(const Matrix4& from, Trs& to)
	{
		// Extract translation directly from the matrix
		to.translation = glm::vec3(from.data[3]);

		// Extract scale from the column vectors’ lengths
		glm::vec3 scale;
		scale.x = glm::length(glm::vec3(from.data[0]));
		scale.y = glm::length(glm::vec3(from.data[1]));
		scale.z = glm::length(glm::vec3(from.data[2]));

		// Assign scale
		to.scale = scale;

		// Prevent divide-by-zero (degenerate scale)
		if (scale.x == 0.0f) scale.x = 1e-8f;
		if (scale.y == 0.0f) scale.y = 1e-8f;
		if (scale.z == 0.0f) scale.z = 1e-8f;

		// Remove scaling from the rotation basis
		glm::mat3 rotationMatrix;
		rotationMatrix[0] = glm::vec3(from.data[0]) / scale.x;
		rotationMatrix[1] = glm::vec3(from.data[1]) / scale.y;
		rotationMatrix[2] = glm::vec3(from.data[2]) / scale.z;

		// Convert rotation matrix to quaternion
		to.rotation = glm::quat_cast(rotationMatrix);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const Matrix4& from, Buffer<Usage>& to,
		renderer::Allocator& allocator)
	{
		const size_t bytes = sizeof(glm::mat4);

		// TODO: first-time conversion RRC support
		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(bytes, to.usage);
		}

		allocator.writeBuffer(to.buffer, &from.data, 0, bytes);
	}


	template <renderer::BufferUsage Usage>
	inline void convert(const Buffer<Usage>& from, Matrix4& to,
		renderer::Allocator& allocator)
	{
		glm::mat4 data;
		allocator.readBuffer(from.buffer, data, 0, from.buffer.size());
		to.data = data;
	}

	template <renderer::BufferUsage Usage>
	inline void convert(const CameraUniform& from, Buffer<Usage>& to,
		renderer::Allocator& allocator)
	{
		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(sizeof(CameraUniform), to.usage);
		}

		allocator.writeBuffer(to.buffer, &from, 0, sizeof(CameraUniform));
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

	inline void convert(const CopcChunk& from, Vector<Point>& to, core::Copc& copc)
	{
		//std::cout << "converting CopcChunk to Vector<Point>\n";
		std::vector<float> positions;
		core::AABB bbox;
		std::vector<uint16_t> r, g, b, a;
		size_t count;

		core::CopcTileset& tileset = copc.tileset(from.tilesetId);

		tileset.readChunk(from.key, count, positions, r, g, b, a);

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

			to.data.emplace_back(Point{ position , packedColor });
		}
		//std::cout << "finished converting CopcChunk to Vector<Point>\n";

	}

	template <renderer::BufferUsage Usage>
	inline void convert(const Vector<Point>& from, VramArray<Usage>& to,
		renderer::VramCache& vramCache)
	{
		const size_t count = from.data.size();
		const size_t bytes = count * sizeof(Point);

		to.vramId = vramCache.create(Usage, from.data);
		to.count = from.data.size();
		
		// Converter to VramCache is just about creating VramCacheEntry
		// and getting its VramCacheId. The actual loading to Vram is done
		// lazily when needed.
		//vramCache.load(to.vramId);
	}

	template <renderer::BufferUsage Usage>
	inline void convert(VramArray<Usage>& from, Vector<Point>& to,
		renderer::VramAllocator& vramAllocator)
	{
	}

	static wgpu::FilterMode toFilter(int gltfFilter)
	{
		switch (gltfFilter)
		{
		case 9728: return wgpu::FilterMode::Nearest;
		case 9729: return wgpu::FilterMode::Linear;
		default:   return wgpu::FilterMode::Linear;
		}
	}

	static wgpu::AddressMode toAddress(int gltfWrap)
	{
		switch (gltfWrap)
		{
		case 10497: return wgpu::AddressMode::Repeat;
		case 33071: return wgpu::AddressMode::ClampToEdge;
		case 33648: return wgpu::AddressMode::MirrorRepeat;
		default:    return wgpu::AddressMode::Repeat;
		}
	}

	//inline void convert(const CpuMesh& from, GpuMesh& to,
	//	renderer::VramCache& vramCache, renderer::Allocator& allocator)
	//{
	//	// Converter to VramCache is just about creating VramCacheEntry
	//	// and getting its VramCacheId. The actual loading to Vram is done
	//	// lazily when needed.
	//	to.verticesVramId = vramCache.create(BufferUsage::Vertex, from.vertices);
	//	to.verticesCount = from.vertices.size();

	//	to.indicesVramId = vramCache.create(BufferUsage::Index, from.indices);
	//	to.indicesCount = from.indices.size();

	//	to.sampler = allocator.createSampler(
	//		toAddress(from.sampler.wrapS),
	//		toFilter(from.sampler.minFilter),
	//		"MeshSampler"
	//	);
	//	
	//	//// ---- Texture (optional but supported) ----
	//	//if (!from.image.pixels.empty())
	//	//{
	//	//	// Create GPU texture
	//	//	to.texture = allocator.createTexture(
	//	//		from.image.width,
	//	//		from.image.height,
	//	//		wgpu::TextureFormat::RGBA8Unorm,
	//	//		TextureUsage::Binding,
	//	//		"MeshTexture"
	//	//	);

	//	//	// Upload pixels
	//	//	allocator.writeTexture(
	//	//		to.texture,
	//	//		from.image.pixels.data(),
	//	//		static_cast<uint32_t>(from.image.width),
	//	//		static_cast<uint32_t>(from.image.height),
	//	//		4 // RGBA8
	//	//	);

	//	//	//// Create sampler
	//	//	to.sampler = allocator.createSampler(
	//	//		toAddress(from.sampler.wrapS),
	//	//		toFilter(from.sampler.minFilter),
	//	//		"MeshSampler"
	//	//	);
	//	//}
	//	//else
	//	//{
	//	//	// Optional: default white texture or null handles
	//	//	//to.texture = {};
	//	//	to.sampler = {};
	//	//}
	//}

	inline void convert(const Vector<MeshVertex>& from, VramArray<BufferUsage::Vertex>& to,
		renderer::VramCache& vramCache)
	{
		if (from.data.empty())
		{
			return;
		}

		to.vramId = vramCache.create(BufferUsage::Vertex, from.data);
		to.count = from.data.size();
	}

	inline void convert(const Vector<uint32_t>& from, VramArray<BufferUsage::Index>& to,
		renderer::VramCache& vramCache)
	{
		if (from.data.empty())
		{
			return;
		}

		to.vramId = vramCache.create(BufferUsage::Index, from.data);
		to.count = from.data.size();
	}

	template<renderer::TextureUsage Usage>
	inline void convert(const Pixels& from, Texture<Usage>& to, renderer::Allocator& allocator)
	{
		if (from.data.empty())
		{
			return;
		}

		if (!to.texture)
		{
			to.texture = allocator.createTexture(from.width, from.height,
				wgpu::TextureFormat::RGBA8Unorm, Usage);
		}

		allocator.writeTexture(
			to.texture,
			from.data.data(),
			from.width,
			from.height,
			4 // RGBA8
		);
	}
}