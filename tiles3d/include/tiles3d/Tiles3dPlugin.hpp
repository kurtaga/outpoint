#pragma once

namespace engine
{

class Engine;

} // namespace engine

namespace tiles3d
{

// Streams 3D Tiles content into the engine as ordinary entities:
// decodes tile content to CPU data, creates a point-cloud entity per tile
// (the engine owns GPU upload + rendering), and drives per-camera selection.
struct Tiles3dPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace tiles3d
