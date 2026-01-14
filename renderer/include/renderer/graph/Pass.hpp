#pragma once

#include <webgpu/webgpu_cpp.h>

#include <string>
#include <cstdint>
#include <functional>
#include <variant>

#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
	struct RenderSubmission;
	class RenderTarget;
	struct RenderPassAttachments;

	struct BindGroupEntry
	{
		uint32_t index;  // slot in shader
		std::variant<Buffer, Texture> value;
	};

	class Pass
	{
	public:
		virtual ~Pass() = default;

		virtual void execute(wgpu::CommandEncoder encoder,
			const RenderSubmission& submission, RenderTarget& renderTarget,
			Device& device, Allocator& allocator) = 0;

			
	protected:
		explicit Pass(std::string name)
			: name_(std::move(name))
		{
		}

		std::string name_;
	};
}