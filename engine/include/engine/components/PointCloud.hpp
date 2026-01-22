#pragma once

#include "renderer/Buffer.hpp"

namespace engine
{
	struct PointCloud
	{
		renderer::Buffer vertexBuffer;
		// WebGPU draw() counts are 32-bit, so keep this to avoid 
		// constant casts.
		uint32_t count = 0; 

		//glm::dmat4 modelMatrix{ 1.0 };
	};
}