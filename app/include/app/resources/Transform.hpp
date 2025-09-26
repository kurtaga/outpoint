#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "rrc/Resource.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"

namespace app
{
	struct TransformTrs
	{
		glm::vec3 translation{ 0.0f };
		glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
		glm::vec3 scale{ 1.0f };
	};

	struct TransformMatrix
	{
		glm::mat4 matrix{ 1.0f };
	};

	struct TransformGpu  
	{
		renderer::Buffer buffer;
		wgpu::BufferUsage usage =
			wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
	};

	//TransformBindGroup
	//{

	//};

	class Transform : public rrc::Resource<TransformTrs, TransformMatrix, TransformGpu>
	{
	public:
		using Trs = TransformTrs;
		using Matrix = TransformMatrix;
		using Gpu = TransformGpu;

		//Transform()
		//{
		//	create<Trs>();
		//	create<Matrix>();
		//}

		Transform(glm::vec3 translation = glm::vec3(0.0f),
			glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
			glm::vec3 scale = glm::vec3(1.0f))
		{
			auto& trs = create<Trs>();
			create<Matrix>(); // TODO: this is hacked

			trs.translation = translation;
			trs.rotation = rotation;
			trs.scale = scale;
		}
	};
}

namespace rrc
{
	template<>
	struct ResourcePolicy<app::Transform>
	{
		using cache = No;
	};
}

namespace app
{
	inline void convert(const app::TransformTrs& from, app::TransformMatrix& to)
	{
		to.matrix =
			glm::translate(glm::mat4(1.0f), from.translation) *
			glm::mat4_cast(from.rotation) *
			glm::scale(glm::mat4(1.0f), from.scale);
	}

	inline void convert(const app::TransformMatrix& from, app::TransformGpu& to,
		renderer::Allocator& allocator)
	{
		const size_t bytes = sizeof(glm::mat4);

		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(bytes, to.usage);
		}

		allocator.writeBuffer(to.buffer, &from.matrix, bytes);
	}

	inline void convert(const app::TransformGpu& from, app::TransformMatrix& to,
		renderer::Allocator& allocator)
	{
		glm::mat4 data;
		allocator.readBuffer(from.buffer, data);
		to.matrix = data;
	}
}
