#pragma once

#include <entt/entt.hpp>

namespace ui
{

struct FrameWindow
{
	bool isOpen = true;

	// Rolling frame-time history (milliseconds) for the sparkline.
	static constexpr int sampleCount = 120;
	float frameMs[sampleCount] = {};
	int sampleOffset = 0;

	void build(entt::registry& registry, entt::entity window);
};

} // namespace ui
