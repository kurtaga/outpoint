#pragma once

#include "rrc/Registry.hpp"

namespace renderer
{
	struct FrameRenderable
	{
		rrc::ResourceHandle<void> geometry;
		rrc::ResourceHandle<void> transform;
	};

	//struct FrameCamera
	//{
	//	rrc::ResourceHandle<rrc::Camera> handle;
	//};

	struct FrameInput
	{
		rrc::ResourceHandle<void> camera;
		std::vector<FrameRenderable> renderables;
	};
}