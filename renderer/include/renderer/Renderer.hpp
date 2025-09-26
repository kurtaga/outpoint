#pragma once

#include <functional>

#include "rrc/Registry.hpp"
#include "Pass.hpp"

namespace renderer
{
	class Device;
	class Allocator;
	class RenderGraph;
	struct RenderTarget;
	struct FrameInput; // sser defines input struct

	class Renderer
	{
	public:
		Renderer(Device& device, Allocator& allocator);

		void render(RenderGraph& renderGraph, FrameInput& frameInput, RenderTarget& renderTarget);

	private:
		Device& device_;
		Allocator& allocator_;
	};
}