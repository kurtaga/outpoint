#include "renderer/Buffer.hpp"

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	wgpu::BufferUsage to_wgpu_usage(BufferUsage usage)
	{
		switch (usage)
		{
		case BufferUsage::Upload:
			return wgpu::BufferUsage::CopySrc | wgpu::BufferUsage::MapWrite;
		case BufferUsage::Readback:
			return wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
		case BufferUsage::Uniform:
			return wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
		case BufferUsage::Storage:
			return wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		case BufferUsage::Vertex:
			return wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::CopySrc;
		case BufferUsage::Index:
			return wgpu::BufferUsage::Index | wgpu::BufferUsage::CopyDst;
		default:
			return wgpu::BufferUsage::None;
		}
	}

	const char* to_string(BufferUsage usage)
	{
		switch (usage)
		{
		case BufferUsage::None:
			return "None";
		case BufferUsage::Upload:
			return "Upload";
		case BufferUsage::Readback:
			return "Readback";
		case BufferUsage::Uniform:
			return "Uniform";
		case BufferUsage::Storage:
			return "Storage";
		case BufferUsage::Vertex:
			return "Vertex";
		case BufferUsage::Index:
			return "Index";
		default:
			return "Unknown";
		}
	}
}