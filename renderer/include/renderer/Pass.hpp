#pragma once

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/ResourceId.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/Framebuffer.hpp"

namespace renderer
{
	class Device;

	struct ColorAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		wgpu::Color clearColor = { 0, 0, 0, 1 };
	};

	struct DepthAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		float clearDepth = 1.0f;
	};

	struct PassBinding
	{
		uint32_t index;
		ResourceId resourceId;
	};

	struct PassBindings
	{
		std::vector<std::vector<PassBinding>> bindGroups;
	};

	class Pass
	{
	public:
		friend class PassBuilder;
		friend class RenderPassBuilder;
		friend class ComputePassBuilder;

		Pass(std::string name);

		virtual ~Pass() = default;

		virtual void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) = 0;

		std::vector<wgpu::BindGroup> createBindGroups(Device& device, rrc::Registry& registry);

		// Getters
		virtual const Pipeline& pipeline() = 0;
		virtual PassBindings& bindings() = 0;
		virtual const char* name() const { return name_.c_str(); }

	protected:
		std::string name_;
	};
}
