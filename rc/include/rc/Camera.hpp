#pragma once

#include <filesystem>

#include "rrc/Registry.hpp"
#include "core/Gaussian.hpp"
#include "core/SplatReader.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"

namespace rrc
{
	struct CameraState
	{
		float fov = 57.3f;
		float nearPlane = 0.1f;
		float farPlane = 1000.0f;
		float aspectRatio = 1.0f;

		glm::mat4 view{ 1.0f };
		glm::mat4 proj{ 1.0f };
		glm::mat4 viewProj{ 1.0f };

		glm::vec2 viewport{ 0.0f }; 
		glm::vec2 focal{ 0.0f };
		glm::vec3 position{ 0.0f };
	};

	struct CameraShader
	{
		glm::mat4 view;
		glm::mat4 proj;
		glm::mat4 viewProjection;
		glm::vec2 focal;
		glm::vec2 viewport;
		alignas(16) glm::vec3 position;
	};

	struct CameraGpu
	{
		renderer::Buffer buffer;
		wgpu::BufferUsage usage =
			wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
	};

	class Camera : public rrc::Resource<CameraState, CameraShader, CameraGpu>
	{
	public:
		using State = CameraState;
		using Shader = CameraShader;
		using Gpu = CameraGpu;

		Camera(float fov, float near, float far, glm::vec2 viewport, float aspect)
		{
			auto& state = create<State>();
			state.fov = fov;
			state.nearPlane = near;
			state.farPlane = far;
			state.aspectRatio = aspect;
			state.viewport = viewport;
		}
	};
	
	template<>
	struct ResourcePolicy<Camera>
	{
		using Cache = No;
	};

	inline void convert(CameraState& from, CameraShader& to)
	{
		// TODO
	}

	inline void convert(CameraShader& from, CameraGpu& to,
		renderer::Allocator& allocator)
	{
		if (!to.buffer)
		{
			to.buffer = allocator.createBuffer(sizeof(CameraState), to.usage);
		}

		allocator.writeBuffer(to.buffer, &from, sizeof(CameraState));
	}
}