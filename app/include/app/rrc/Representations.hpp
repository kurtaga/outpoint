#pragma once

#include <type_traits>

#include <webgpu/webgpu_cpp.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/CopcLoader.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/VramCache.hpp"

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

	struct FileCopc : public File<FileType::Copc>
	{
		core::AABB bbox;

		double rootSpacing = 0.0;
	};

	struct CopcChunk
	{
		core::CopcVoxelKey key;
	};

	struct Point
	{
		glm::vec3 position;
		uint32_t rgba;
	};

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

	struct Matrix
	{
		glm::mat4 data{ 1.0f };

		static Matrix identity() { return Matrix(); }

		Matrix operator*(const Matrix& rhs) const { return { data * rhs.data }; }
	};

	// Gpu representations
	template <renderer::BufferUsage Usage>
	struct Buffer
	{
		renderer::Buffer buffer;
		renderer::BufferUsage usage = Usage;
	};

	template <renderer::BufferUsage Usage>
	struct VramArray
	{
		renderer::VramCacheId vramId;
		renderer::BufferUsage usage = Usage;
		
		size_t count = 0;
	};

	struct CameraState
	{
		glm::mat4 view;           // 0–63
		glm::mat4 proj;           // 64–127
		glm::mat4 viewProjection; // 128–191
		glm::mat4 inverseViewProjection;

		glm::vec2 viewport;       // 192–199
		glm::vec2 focal;          // 200–207

		glm::vec3 translation;    // 208–219, padded to 224
		float _padding;           // explicit pad to make struct size multiple of 16
	};
	static_assert(sizeof(CameraState) % 16 == 0);
}