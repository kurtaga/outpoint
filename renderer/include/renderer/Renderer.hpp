#pragma once

#include "rrc/Registry.hpp"

namespace renderer
{
	class Device;
	class Allocator;
	struct FrameInput;
	struct RenderTarget;

	class Renderer
	{
	public:
		Renderer(Device& device, Allocator& allocator);

		void render(rrc::Registry& rrc, FrameInput& frameInput, RenderTarget& renderTarget);

	private:
		Device& device_;
		Allocator& allocator_;
	};
}