#include "engine/CameraControllerPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/FlyCameraController.hpp"
#include "engine/GlobeCameraController.hpp"

namespace engine
{

void CameraControllerPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(CameraControllerPlugin, FramePlugin);
	OP_REQUIRE_PLUGIN(CameraControllerPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(CameraControllerPlugin, InputPlugin);
}

void CameraControllerPlugin::build(Engine& engine)
{
	// Built-in camera controllers.
	controllers::add<FlyCameraController>(engine);
	controllers::add<GlobeCameraController>(engine);
}

} // namespace engine