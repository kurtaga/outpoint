#include "renderer/RenderPipeline.hpp"

namespace renderer
{

RenderPipeline::RenderPipeline(wgpu::RenderPipeline handle, std::string label)
	: pipeline_(std::move(handle)), label_(std::move(label))
{
}

RenderPipeline::~RenderPipeline()
{
	pipeline_ = nullptr;
}

RenderPipeline::RenderPipeline(RenderPipeline&& other) noexcept
	: pipeline_(std::move(other.pipeline_)), label_(std::move(other.label_))
{
	other.pipeline_ = nullptr;
}

RenderPipeline& RenderPipeline::operator=(RenderPipeline&& other) noexcept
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
