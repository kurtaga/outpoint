#include "renderer/BindGroupLayout.hpp"

namespace renderer
{

BindGroupLayout::BindGroupLayout(wgpu::BindGroupLayout handle, std::string label)
	: layout_(std::move(handle)), label_(std::move(label))
{
}

BindGroupLayout::~BindGroupLayout()
{
	layout_ = nullptr;
}

BindGroupLayout::BindGroupLayout(BindGroupLayout&& other) noexcept
	: layout_(std::move(other.layout_)), label_(std::move(other.label_))
{
	other.layout_ = nullptr;
}

BindGroupLayout& BindGroupLayout::operator=(BindGroupLayout&& other) noexcept
{
	if (this != &other)
	{
		layout_ = std::move(other.layout_);
		label_ = std::move(other.label_);
		other.layout_ = nullptr;
	}
	return *this;
}

} // namespace renderer
