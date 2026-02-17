#include "renderer/ComputePipeline.hpp"

namespace renderer
{

ComputePipeline::ComputePipeline(wgpu::ComputePipeline handle, std::string_view label)
	: pipeline_(std::move(handle)), label_(std::string(label))
{
}

ComputePipeline::~ComputePipeline()
{
	pipeline_ = nullptr;
}

ComputePipeline::ComputePipeline(ComputePipeline&& other) noexcept
	: pipeline_(std::move(other.pipeline_)), label_(std::move(other.label_))
{
	other.pipeline_ = nullptr;
}

ComputePipeline& ComputePipeline::operator=(ComputePipeline&& other) noexcept
{
	if (this != &other)
	{
		pipeline_ = std::move(other.pipeline_);
		label_ = std::move(other.label_);
		other.pipeline_ = nullptr;
	}

	return *this;
}

} // namespace renderer
