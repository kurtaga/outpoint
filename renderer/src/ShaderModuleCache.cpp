#include "renderer/ShaderModuleCache.hpp"

#include "core/Log.hpp"
#include "renderer/Device.hpp"
#include "renderer/ShaderSource.hpp"

namespace renderer
{

wgpu::ShaderModule ShaderModuleCache::get(Device& device,
	const ShaderSource& source)
{
	if (auto it = cache_.find(source.hash()); it != cache_.end())
	{
		return it->second;
	}

	wgpu::ShaderModule module =
		device.createShaderModule(source.code(), source.label());

	return cache_.emplace(source.hash(), module).first->second;
}

} // namespace renderer
