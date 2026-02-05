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

	core::Matrix4f worldMatrix{ 1.0 }; // view-relative
};

struct GaussianSplatDrawItem
{
	const renderer::Buffer* gaussianBuffer = nullptr;
	const renderer::Buffer* depthBuffer = nullptr; // for sorting
	const renderer::Buffer* indexBuffer = nullptr;

	uint32_t count = 0;

	core::Matrix4f worldMatrix{ 1.0f }; // view-relative
};

// Flat lists of things to draw.
// Lives in renderer space as we do not want renderer to work on ecs.
struct DrawList
{
	std::vector<PointCloudDrawItem> pointCloudItems;
	std::vector<GaussianSplatDrawItem> gaussianSplatItems;
};

} // namespace engine
