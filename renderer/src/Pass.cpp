#include "renderer/Pass.hpp"

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "renderer/Device.hpp"
#include "renderer/Pipeline.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/Framebuffer.hpp"

namespace renderer
{
	Pass::Pass(std::string name)
		: name_(std::move(name))
	{
	}

    std::vector<wgpu::BindGroup> Pass::createBindGroups(Device& device, 
        rrc::Registry& registry)
    {
        std::vector<wgpu::BindGroup> groups;

        size_t groupSize = bindings().bindGroups.size();
        for (size_t groupIndex = 0; groupIndex < groupSize; groupIndex++)
        {
            auto& groupBindings = bindings().bindGroups[groupIndex];
            if (groupBindings.empty())
            {
                continue;
            }

            std::vector<wgpu::BindGroupEntry> entries;

            for (auto& binding : groupBindings)
            {
                auto& base = registry.get(binding.resourceId.name, binding.resourceId.type);
                auto* bindable = dynamic_cast<resources::BufferGpu*>(&base);

                if (!bindable)
                {
                    throw std::runtime_error("Unsupported type for automatic binding: "
                        + std::string(binding.resourceId.type.name()));
                }

                entries.push_back({
                    .binding = binding.index,
                    .buffer = bindable->buffer.handle(),
                    .offset = 0,
                    .size = bindable->buffer.size()
                });
            }

            wgpu::BindGroupDescriptor desc{};
            desc.layout = pipeline().bindGroupLayout(groupIndex);
            desc.entryCount = static_cast<uint32_t>(entries.size());
            desc.entries = entries.data();

            if (groupIndex >= groups.size())
            {
                groups.resize(groupIndex + 1);
            }

            groups[groupIndex] = device.handle().CreateBindGroup(&desc);
        }

        return groups;
    }
}
