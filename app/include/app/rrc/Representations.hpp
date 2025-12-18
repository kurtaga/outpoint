#pragma once

#include <type_traits>

#include <webgpu/webgpu_cpp.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "renderer/Buffer.hpp"
#include "renderer/VramCache.hpp"
#include "core/Copc.hpp"
#include "core/GltfReader.hpp"

namespace app
{
	// Filesystem representations
	enum class FileType
	{
		Las,
		Copc,
		Splat,
		Ply
	};

	template<FileType Type>
	struct File
	{
		std::filesystem::path path;
		FileType fileType = Type;
	};

	struct FileLas : public File<FileType::Las>
	{
		core::AABB bbox;
	}; 

	enum class PixelFormat
	{
		None = 0,

		// Unsigned normalized
		R8Unorm,
		Rg8Unorm,
		Rgb8Unorm,
		Rgba8Unorm
	};

	struct Pixels
	{
		uint32_t width;
		uint32_t height;

		PixelFormat format = PixelFormat::None;

		std::vector<uint8_t> data;
	};

	struct CopcChunk
	{
		core::CopcTilesetId tilesetId;
		core::CopcKey key;

		double spacing = 0.0; // TODO: remove, does this belong here? - i think it does
		size_t pointCount = 0;
	};

	struct Point
	{
		glm::vec3 position;
		uint32_t rgba;
	};

	struct MeshVertex
	{
		glm::vec3 position;
		glm::vec3 normal;
		glm::vec2 uv;
		uint32_t rgba; // fallback
	};

	struct CameraUniform
	{
		uint32_t width;
		uint32_t height;

		float near;
		float far;

		float fovY;
		float pad0_;
		glm::vec2 focalLength;

		glm::vec3 position;
		float _pad1;

		glm::mat4 view;
		glm::mat4 inverse_view;
		glm::mat4 projection;
		glm::mat4 inverse_projection;
		glm::mat4 viewProjection;
		glm::mat4 inverseViewProjection;

		glm::vec3 forward;
		float _pad2;
		glm::vec3 up;
		float _pad3;
	};
	static_assert(sizeof(CameraUniform) % 16 == 0);


	// Cpu representations
	template <typename T>
	struct Vector
	{
		std::vector<T> data;
	};

	struct Trs
	{
		glm::vec3 translation{ 0.0f };
		glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec3 scale{ 1.0f };
	};

	struct Matrix4
	{
		glm::mat4 data{ 1.0f };

		static Matrix4 identity() { return Matrix4(); }

		Matrix4 operator*(const Matrix4& rhs) const { return { data * rhs.data }; }
	};

	// Gpu representations
	template <renderer::BufferUsage Usage>
	struct Buffer
	{
		renderer::Buffer buffer;
		renderer::BufferUsage usage = Usage;
	};

	template<renderer::TextureUsage Usage>
	struct Texture
	{
		renderer::Texture texture;
		renderer::TextureUsage usage = Usage;
	};

	template <renderer::BufferUsage Usage>
	struct VramArray
	{
		renderer::VramCacheId vramId;
		renderer::BufferUsage usage = Usage;

		size_t count = 0;
	};
}