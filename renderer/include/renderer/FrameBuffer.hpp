#pragma once

#include "rrc/Resource.hpp"
#include "rc/Texture.hpp"

namespace renderer
{
	struct FrameBuffer
	{
		renderer::Texture& depthTexture;
		std::vector<renderer::Texture&> colorTextures;
	};
}