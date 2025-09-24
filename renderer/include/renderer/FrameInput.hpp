#pragma once

#include "rrc/Registry.hpp"
#include "rc/Transform.hpp"
#include "rc/Camera.hpp"

namespace renderer
{
	struct FrameRenderable
	{
		rrc::ResourceHandle<void> geometry;
		rrc::ResourceHandle<rrc::Transform> transform;
	};

	//struct FrameCamera
	//{
	//	rrc::ResourceHandle<rrc::Camera> handle;
	//};

	struct FrameInput
	{
		rrc::ResourceHandle<rrc::Camera> camera;
		std::vector<FrameRenderable> renderables;
	};
}