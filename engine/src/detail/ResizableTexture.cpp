#include "engine/detail/ResizableTexture.hpp"

#include "renderer/Device.hpp"

namespace engine
{

ResizableTexture::ResizableTexture(renderer::Device& device,
	const ResizableTextureDesc& desc)
	: device_(&device), format_(desc.format), usage_(desc.usage),
	label_(desc.label)
{
}

ResizableTexture::ResizableTexture(ResizableTexture&& other) noexcept
	: device_(other.device_), texture_(std::move(other.texture_)),
	format_(other.format_), usage_(other.usage_),
	label_(std::move(other.label_))
{
	other.device_ = nullptr;
}

ResizableTexture& ResizableTexture::operator=(ResizableTexture&& other) noexcept
{
	if (this != &other)
	{
		device_ = other.device_;
		texture_ = std::move(other.texture_);
		format_ = other.format_;
		usage_ = other.usage_;
		label_ = std::move(other.label_);

		other.device_ = nullptr;
	}

	return *this;
}

bool ResizableTexture::resize(uint32_t width, uint32_t height)
{
	if (width == 0 || height == 0)
	{
		return false; // invalid dimensions
	}

	if (texture_ && texture_.width() == width && texture_.height() == height)
	{
		return false; // no resize needed
	}

	// Create new (resized) texture.
	texture_ = device_->createTexture({
		.width = width,
		.height = height,
		.format = format_,
		.usage = usage_,
		.label = label_
	});

	return true;
}

} // namespace engine
