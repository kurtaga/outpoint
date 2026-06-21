#pragma once

#include <unordered_map>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class Device;
class ShaderSource;

class ShaderModuleCache
{
public:
	[[nodiscard]] wgpu::ShaderModule get(Device& device,
		const ShaderSource& source);

private:
	std::unordered_map<size_t, wgpu::ShaderModule> cache_;
};

} // namespace renderer
