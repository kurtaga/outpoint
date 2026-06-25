#pragma once

namespace engine
{

class Engine;

struct GpuMetricsPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine