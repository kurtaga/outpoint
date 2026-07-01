#pragma once

namespace engine
{

class Engine;

struct FlyCameraController
{
	float movementSpeed = 1.0;
};

struct FlyCameraControllerState
{

};


struct CameraControllerPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine