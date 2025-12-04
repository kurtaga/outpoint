#pragma once

#include <type_traits>

#include <webgpu/webgpu_cpp.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "renderer/Buffer.hpp"
#include "renderer/VramCache.hpp"
#include "core/Copc.hpp"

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

	struct CopcChunk
	{
		core::CopcTilesetId tilesetId;
		core::CopcKey key;
		double spacing = 0.0; // TODO: remove, does not belong here
		size_t pointCount = 0;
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
		glm::mat4 projection;
		glm::mat4 viewProjection;
		glm::mat4 inverseViewProjection;

		glm::vec3 forward;
		float _pad2;
		glm::vec3 up;
		float _pad3;
	};
	static_assert(sizeof(CameraUniform) % 16 == 0);

	//struct CameraUniform
	//{
	//	glm::mat4 view;           // 0–63
	//	glm::mat4 projection;           // 64–127
	//	glm::mat4 viewProjection; // 128–191
	//	glm::mat4 inverseViewProjection;

	//	glm::vec2 viewport;       // 192–199
	//	glm::vec2 focal;          // 200–207

	//	glm::vec3 translation;    // 208–219, padded to 224
	//	float _padding;           // explicit pad to make struct size multiple of 16
	//};
	//static_assert(sizeof(CameraUniform) % 16 == 0);
}