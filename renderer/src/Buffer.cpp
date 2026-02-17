#include "renderer/Buffer.hpp"

namespace renderer
{

Buffer::Buffer(wgpu::Buffer handle, const BufferDesc& desc)
	: buffer_(std::move(handle))
	, size_(desc.size)
	, usage_(desc.usage)
	, label_(desc.label)
{
}

} // namespace renderer
