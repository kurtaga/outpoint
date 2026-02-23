#pragma once

#include <cstddef>

namespace engine
{

enum class Stage
{
	Startup,
	Input,
	Update,
	PostUpdate,
	Sync,
	Extract,
	Prepare,
	Queue,
	Draw,
	Present,
	Cleanup,

	Count
};

constexpr size_t StageCount = static_cast<size_t>(Stage::Count);

} // namespace engine
