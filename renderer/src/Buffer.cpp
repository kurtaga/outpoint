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

Buffer::~Buffer()
{
	buffer_ = nullptr;
}

Buffer::Buffer(Buffer&& other) noexcept
	: buffer_(std::move(other.buffer_))
	, size_(other.size_)
	, usage_(other.usage_)
	, label_(std::move(other.label_))
{
	other.buffer_ = nullptr;
	other.size_ = 0;
}

Buffer& Buffer::operator=(Buffer&& other) noexcept
{
	if (this != &other)
	{
		buffer_ = std::move(other.buffer_);
		size_ = other.size_;
		usage_ = other.usage_;
		label_ = std::move(other.label_);

		other.buffer_ = nullptr;
		other.size_ = 0;
	}
	return *this;
}

} // namespace renderer
