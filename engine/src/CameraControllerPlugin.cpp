#include "engine/CameraControllerPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/CameraPlugin.hpp"

namespace engine
{

namespace // anonymous
{


} // anonymous namespace


void CameraControllerPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(CameraControllerPlugin, CameraPlugin);
}

void CameraControllerPlugin::build(Engine& engine)
{

}

} // namespace engine