#pragma once

#include "engine/StartupPhases.hpp"

namespace engine
{

class Engine;

// World tag.
struct Main
{
};

// Frame phase tags.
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

}