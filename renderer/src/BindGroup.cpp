#include "renderer/BindGroup.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Sampler.hpp"

namespace renderer
{

namespace bg
{

wgpu::BindGroupEntry buffer(uint32_t binding, const Buffer& buffer,
	uint64_t offset, uint64_t size)
{
	wgpu::BindGroupEntry entry{};
	entry.binding = binding;
	entry.buffer = buffer.handle();
	entry.offset = offset;
	entry.size = size > 0 ? size : buffer.size() - offset;

	return entry;
}

wgpu::BindGroupEntry sampler(uint32_t binding, const Sampler& sampler)
{
	wgpu::BindGroupEntry entry{};
	entry.binding = binding;
	entry.sampler = sampler.handle();

	return entry;
}

wgpu::BindGroupEntry texture(uint32_t binding, const Texture& texture)
{
	wgpu::BindGroupEntry entry{};
	entry.binding = binding;
	entry.textureView = texture.createView();

	return entry;
}

wgpu::BindGroupEntry texture(uint32_t binding, wgpu::TextureView view)
{
	wgpu::BindGroupEntry entry{};
	entry.binding = binding;
	entry.textureView = view;

	return entry;
}

} // namespace bg

BindGroup::BindGroup(wgpu::BindGroup handle, std::string label)
	: bindGroup_(std::move(handle)), label_(std::move(label))
{
}

BindGroup::~BindGroup()
{
	bindGroup_ = nullptr;
}

BindGroup::BindGroup(BindGroup&& other) noexcept
	: bindGroup_(std::move(other.bindGroup_)), label_(std::move(other.label_))
{
	other.bindGroup_ = nullptr;
}

BindGroup& BindGroup::operator=(BindGroup&& other) noexcept
{
	if (this != &other)
	{
		bindGroup_ = std::move(other.bindGroup_);
		label_ = std::move(other.label_);
		other.bindGroup_ = nullptr;
	}

	return *this;
}

} // namespace renderer
