#include "graphics/Descriptors.hpp"

#include "core/Hash.hpp"

std::size_t std::hash<graphics::ShaderSourceDescriptor>::operator()(
	const graphics::ShaderSourceDescriptor& source) const
{
	std::size_t seed = 0;

	core::hash::field(seed, std::string_view{ source.code });

	return seed;
}

std::size_t std::hash<graphics::BindGroupLayoutDescriptor>::operator()(
	const graphics::BindGroupLayoutDescriptor& desc) const
{
	std::size_t seed = 0;

	for (const wgpu::BindGroupLayoutEntry& entry : desc.entries)
	{
		core::hash::field(seed, entry.binding);
		core::hash::field(seed, entry.visibility);

		core::hash::field(seed, entry.buffer.type);
		core::hash::field(seed, entry.buffer.hasDynamicOffset);
		core::hash::field(seed, entry.buffer.minBindingSize);

		core::hash::field(seed, entry.sampler.type);

		core::hash::field(seed, entry.texture.sampleType);
		core::hash::field(seed, entry.texture.viewDimension);
		core::hash::field(seed, entry.texture.multisampled);

		core::hash::field(seed, entry.storageTexture.access);
		core::hash::field(seed, entry.storageTexture.format);
		core::hash::field(seed, entry.storageTexture.viewDimension);
	}

	return seed;
}
