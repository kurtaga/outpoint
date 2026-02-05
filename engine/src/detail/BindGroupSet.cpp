#include "engine/detail/BindGroupSet.hpp"

#include "renderer/Device.hpp"

namespace engine
{

BindGroupSet::BindGroupSet(renderer::Device& device,
	renderer::BindGroupLayoutDesc layoutDesc)
	: device_(&device)
	, layout_(device.createBindGroupLayout(std::move(layoutDesc)))
{
}

BindGroupSet::~BindGroupSet() = default;

BindGroupSet::BindGroupSet(BindGroupSet&& other) noexcept
	: device_(other.device_)
	, layout_(std::move(other.layout_))
	, group_(std::move(other.group_))
{
	other.device_ = nullptr;
}

BindGroupSet& BindGroupSet::operator=(BindGroupSet&& other) noexcept
{
	if (this != &other)
	{
		device_ = other.device_;
		layout_ = std::move(other.layout_);
		group_ = std::move(other.group_);
		other.device_ = nullptr;
	}
	return *this;
}

void BindGroupSet::build(const renderer::BindGroupDesc& desc)
{
	group_ = device_->createBindGroup(layout_, desc);
}

void BindGroupSet::bind(wgpu::RenderPassEncoder& encoder, uint32_t group,
	std::span<const uint32_t> dynamicOffsets) const
{
	encoder.SetBindGroup(group, group_.handle(),
		static_cast<uint32_t>(dynamicOffsets.size()),
		dynamicOffsets.data());
}

void BindGroupSet::bind(wgpu::ComputePassEncoder& encoder, uint32_t group,
	std::span<const uint32_t> dynamicOffsets) const
{
	encoder.SetBindGroup(group, group_.handle(),
		static_cast<uint32_t>(dynamicOffsets.size()),
		dynamicOffsets.data());
}

} // namespace engine
