#include "renderer/PipelineLayout.hpp"

namespace renderer
{

PipelineLayout::PipelineLayout(wgpu::PipelineLayout handle, std::string label)
	: layout_(std::move(handle)), label_(std::move(label))
{
}

PipelineLayout::~PipelineLayout()
{
	layout_ = nullptr;
}

PipelineLayout::PipelineLayout(PipelineLayout&& other) noexcept
	: layout_(std::move(other.layout_)), label_(std::move(other.label_))
{
	other.layout_ = nullptr;
}

PipelineLayout& PipelineLayout::operator=(PipelineLayout&& other) noexcept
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
