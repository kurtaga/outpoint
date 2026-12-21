#pragma once

// Forward declare.
namespace engine
{

class Engine;

} // namespace engine

namespace gltf
{

struct GltfPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace gltf
