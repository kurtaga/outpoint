#pragma once

namespace engine
{

// Tag component - entities with this are excluded from rendering.
// Used by tiles3d for visibility sync with cesium-native's LOD system.
struct Hidden {};

} // namespace engine
