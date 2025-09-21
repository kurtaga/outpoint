#pragma once

#include "rrc/Resource.hpp"
#include "rc/Transform.hpp"
#include "rc/Camera.hpp"

namespace renderer
{
	struct FrameRenderItem
	{
		rrc::RawHandle handle;
		rrc::TypedHandle<rrc::Transform> transformHandle;
	};

	struct FrameCamera
	{
		rrc::TypedHandle<rrc::Camera> handle;
	};

	struct FrameInput
	{
		FrameCamera camera;
		std::vector<FrameRenderItem> renderItems;
	};
}