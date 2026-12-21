#pragma once

#include "engine/StartupSchedules.hpp"

namespace engine
{

class Engine;

// World tag.
struct Main
{
};

// Frame schedule tags.
struct PreUpdate
{
};

struct Update
{
};

struct PostUpdate
{
};

struct EngineStopEvent
{
};

struct MainPlugin
{
	void build(Engine& engine);
};

} // namespace engine
