#pragma once

#include <functional>

#include "rrc/Registry.hpp"
#include "Pass.hpp"

namespace renderer
{
	class Device;
	class Allocator;
	class RenderGraph;
	class RenderTarget;
	struct RenderSubmission; // user defines input struct

	class Renderer
	{
	public:
		Renderer(Device& device, Allocator& allocator);

		void render(RenderGraph& renderGraph, const RenderSubmission& submission,
			RenderTarget& renderTarget);

	private:
		Device& device_;
		Allocator& allocator_;
	};
}