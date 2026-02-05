#pragma once

#include <cstdint>

namespace renderer
{

class Buffer;

struct BufferSpan
{
	Buffer* buffer = nullptr;

	uint64_t offsetBytes;
	uint64_t sizeBytes;
};

} // namespace renderer