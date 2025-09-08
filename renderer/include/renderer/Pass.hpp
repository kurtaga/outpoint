#pragma once

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/ResourceId.hpp"

namespace renderer
{
	class Device;

	struct Binding
	{
		uint32_t index;
		ResourceId resourceId;
	};

	class Pass
	{
	public:
		friend class PassBuilder;

		Pass(std::string name);

		virtual ~Pass() = default;

		virtual void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) = 0;

		std::vector<wgpu::BindGroup> createBindGroups(Device& device, rrc::Registry& registry);

		virtual void build(Device& device) = 0;

		// Getters
		virtual PipelineDesc& pipelineDescriptor() = 0;
		virtual const Pipeline& pipeline() = 0;
		virtual const char* name() const { return name_.c_str(); }

	protected:
		std::vector<std::vector<Binding>> bindGroups_;
		std::string name_;
	};
}
