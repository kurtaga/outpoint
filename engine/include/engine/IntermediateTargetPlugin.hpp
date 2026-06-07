#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Texture.hpp"

namespace engine
{

class Engine;

struct IntermediateTarget
{
	static constexpr bool in_place_delete = true;

	renderer::Texture texture;
	wgpu::TextureView view;

	wgpu::Color clearColor = { 0.0, 0.0, 0.0, 1.0 };
};

struct IntermediateTargetPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine
