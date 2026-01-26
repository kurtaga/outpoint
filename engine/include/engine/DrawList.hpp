#pragma once

#include <cstdint>
#include <vector>

#include "core/Matrix.hpp"

namespace renderer
{

class Buffer;

} // namespace renderer

namespace engine
{

struct PointCloudDrawItem
{
	const renderer::Buffer* vertexBuffer = nullptr;
	uint32_t count = 0;
	float pointSpacingMeters = 1.0f;

	core::Matrix4f worldMatrix{ 1.0 };
};

// Flat list of things to draw. No view info - just drawables.
struct DrawList
{
	std::vector<PointCloudDrawItem> pointCloudItems;
	// Future: std::vector<MeshDraw> meshes;
};

} // namespace engine
