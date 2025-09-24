#pragma once

#include <functional>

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
		using RenderFunc = std::function<void(
			rrc::Registry&,
			FrameInput&,
			RenderTarget&,
			Device&,
			Allocator&
			)>;

		Renderer(Device& device, Allocator& allocator);

		void render(rrc::Registry& rrc, FrameInput& frameInput, RenderTarget& renderTarget);

		// TODO: debug
		template<typename Func>
		void renderDebug(Func&& func, rrc::Registry& rrc, FrameInput& frameInput, RenderTarget& renderTarget)
		{
			func(rrc, frameInput, renderTarget, device_, allocator_);
		}

	private:
		Device& device_;
		Allocator& allocator_;
	};
}