#include "renderer/Texture.hpp"

namespace renderer
{

Texture::Texture(wgpu::Texture handle, const TextureDesc& desc)
	: texture_(std::move(handle))
	, width_(desc.width)
	, height_(desc.height)
	, depthOrArrayLayers_(desc.depthOrArrayLayers)
	, format_(desc.format)
	, usage_(desc.usage)
	, mipLevelCount_(desc.mipLevelCount)
	, sampleCount_(desc.sampleCount)
	, label_(desc.label)
{
}

Texture::~Texture()
{
	texture_ = nullptr;
}

Texture::Texture(Texture&& other) noexcept
	: texture_(std::move(other.texture_))
	, width_(other.width_)
	, height_(other.height_)
	, depthOrArrayLayers_(other.depthOrArrayLayers_)
	, format_(other.format_)
	, usage_(other.usage_)
	, mipLevelCount_(other.mipLevelCount_)
	, sampleCount_(other.sampleCount_)
	, label_(std::move(other.label_))
{
	other.texture_ = nullptr;
	other.width_ = 0;
	other.height_ = 0;
	other.depthOrArrayLayers_ = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept
{
	if (this != &other)
	{
		texture_ = std::move(other.texture_);
		width_ = other.width_;
		height_ = other.height_;
		depthOrArrayLayers_ = other.depthOrArrayLayers_;
		format_ = other.format_;
		usage_ = other.usage_;
		mipLevelCount_ = other.mipLevelCount_;
		sampleCount_ = other.sampleCount_;
		label_ = std::move(other.label_);

		other.texture_ = nullptr;
		other.width_ = 0;
		other.height_ = 0;
		other.depthOrArrayLayers_ = 0;
	}
	return *this;
}

wgpu::TextureView Texture::createView() const
{
	return texture_.CreateView();
}

wgpu::TextureView Texture::createView(const wgpu::TextureViewDescriptor& desc) const
{
	return texture_.CreateView(&desc);
}

uint32_t Texture::bytesPerPixel() const
{
	// Only common formats supported. Add more as needed.
	switch (format_)
	{
	// 1 byte
	case wgpu::TextureFormat::R8Unorm:
		return 1;

	// 2 bytes
	case wgpu::TextureFormat::RG8Unorm:
	case wgpu::TextureFormat::R16Float:
		return 2;

	// 4 bytes
	case wgpu::TextureFormat::RGBA8Unorm:
	case wgpu::TextureFormat::RGBA8UnormSrgb:
	case wgpu::TextureFormat::BGRA8Unorm:
	case wgpu::TextureFormat::BGRA8UnormSrgb:
	case wgpu::TextureFormat::R32Float:
	case wgpu::TextureFormat::RG16Float:
		return 4;

	// 8 bytes
	case wgpu::TextureFormat::RGBA16Float:
	case wgpu::TextureFormat::RG32Float:
		return 8;

	// 16 bytes
	case wgpu::TextureFormat::RGBA32Float:
		return 16;

	default:
		return 0;
	}
}

} // namespace renderer
