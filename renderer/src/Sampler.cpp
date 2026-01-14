#include "renderer/Sampler.hpp"

namespace renderer
{

Sampler::Sampler(wgpu::Sampler handle, const SamplerDesc& desc)
	: sampler_(std::move(handle)), label_(desc.label)
{
}

Sampler::~Sampler()
{
	sampler_ = nullptr;
}

Sampler::Sampler(Sampler&& other) noexcept
	: sampler_(std::move(other.sampler_))
	, label_(std::move(other.label_))
{
	other.sampler_ = nullptr;
}

Sampler& Sampler::operator=(Sampler&& other) noexcept
{
	if (this != &other)
	{
		sampler_ = std::move(other.sampler_);
		label_ = std::move(other.label_);

		other.sampler_ = nullptr;
	}
	return *this;
}

} // namespace renderer
