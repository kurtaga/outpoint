#pragma once

#include <vector>

#include "rrc/Representation.hpp"
#include "renderer/Texture.hpp"

namespace rc
{

	struct TextureGpu : rrc::Representation
	{
		renderer::Texture texture;

		TextureGpu() = default;

		TextureGpu(renderer::Texture texture_)
			: texture(texture_)
		{
		}

		const char* name() const override { return "TextureGpu"; }
	};
}