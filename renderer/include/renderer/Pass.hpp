#pragma once

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/ResourceId.hpp"
#include "core/FrameInput.hpp"
#include "core/FrameBuffer.hpp"

namespace renderer
{
	class Device;

	struct Binding
	{
		uint32_t index;
		Buffer buffer;

		bool dynamic = false; // Is dynamic
		uint64_t stride = 0; // Size of dynamic slice
		uint64_t offset = 0; // Dynamic offset
	};

	class Pass
	{
	public:
		friend class PassBuilder;

		Pass(std::string name);

		virtual ~Pass() = default;

		void bind(uint32_t group, uint32_t index, Buffer buffer,
			bool dynamic = false, uint64_t stride = 0, uint64_t offset = 0)
		{
			Binding binding{ index, buffer, dynamic, stride, offset };

			if (group >= bindings_.size())
			{
				bindings_.resize(group + 1);
			}

			auto& groupBindings = bindings_[group];

			// check if an entry for this index already exists
			auto it = std::find_if(groupBindings.begin(), groupBindings.end(),
				[&](const Binding& b)
				{ 
					return b.index == index;
				}
			);

			if (it != groupBindings.end())
			{
				*it = binding; // replace
			}
			else
			{
				groupBindings.push_back(binding); // insert
			}
		}

		virtual void execute(Device& device, wgpu::CommandEncoder& encoder,
			rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer& frameBuffer) = 0;

		// Getters
		virtual PipelineDesc& pipelineDescriptor() = 0;
		virtual const char* name() const { return name_.c_str(); }

	protected:
		std::vector<std::vector<Binding>> bindings_;
		std::string name_;
	};
}
