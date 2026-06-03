#pragma once

#include <functional>
#include <memory>
#include <semaphore>
#include <thread>

#include <entt/entt.hpp>

#include "engine/Schedule.hpp"

namespace engine
{

struct World; // forward declare

using ExtractFn = std::function<void(entt::registry&, entt::registry&)>;

using UpdateFn = std::function<void(World&)>;

namespace world
{

void default_update(World& world);

} // namespace world

struct WorldThread
{
	// Semaphores are non-moveable.
	std::binary_semaphore worldFinished{ 1 };
	std::binary_semaphore extractFinished{ 0 };
	std::jthread thread;

	~WorldThread()
	{
		worldFinished.acquire();

		thread.request_stop();

		extractFinished.release();

		// std::jthread dtor will then join.
	}
};

struct World
{
	entt::registry registry;

	entt::dense_map<entt::id_type, Schedule> schedules;

	// Stage order.
	std::vector<entt::id_type> startupOrder;
	std::vector<entt::id_type> frameOrder;
	bool hasStarted = false;

	// unique_ptr because WorldThread is non-movable.
	std::unique_ptr<WorldThread> thread;

	ExtractFn extract;
	UpdateFn update = world::default_update;
};

} // namespace engine