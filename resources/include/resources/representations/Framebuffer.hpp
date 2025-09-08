#pragma once

#include <vector>

#include "rrc/Representation.hpp"
#include "renderer/Texture.hpp"

namespace resources
{

	struct TextureGpu : rrc::Representation
	{
		renderer::Texture texture;

		TextureGpu() = default;

		TextureGpu(renderer::Texture tex)
			: texture(tex)
		{
		}

		const char* name() const override { return "TextureGpu"; }
	};
}