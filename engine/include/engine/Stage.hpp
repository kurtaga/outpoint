#pragma once

#include <cstddef>

namespace engine
{

enum class Stage
{
	Input,
	Update,
	Sync,
	Extract,
	Prepare,
	Queue,
	Draw,
	Cleanup,

	Count
};

constexpr size_t StageCount = static_cast<size_t>(Stage::Count);

} // namespace engine
