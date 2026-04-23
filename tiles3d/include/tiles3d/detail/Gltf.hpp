#pragma once

// glTF Utilities
//
// glTF is a scene graph format. Key concepts:
//
// - Model: root container holding all data
// - Scene: collection of root nodes (model can have multiple scenes)
// - Node: transform node in hierarchy, may reference a mesh
// - Mesh: collection of primitives (geometry)
// - Primitive: actual vertex data with mode (POINTS, TRIANGLES, etc.)
//
// Vertex data is accessed through:
// - Accessor: describes how to interpret buffer data (type, count, component type)
// - BufferView: slice of a buffer (offset, length, stride)
// - Buffer: raw binary data
//
// Data flow: Primitive.attributes["POSITION"] -> accessorIndex -> Accessor -> BufferView -> Buffer

#include <cstdint>
#include <optional>
#include <cstddef>

#include <glm/glm.hpp>
#include <CesiumGltf/Model.h>

namespace tiles3d::gltf
{

// Non-owning view into accessor buffer data.
// Provides pointer to first element, stride between elements, and element count.
// Use stride when iterating: ptr + i * stride
struct AccessorView
{
    const std::byte* data = nullptr;
    size_t stride = 0;
    size_t count = 0;
};

// Returns a view into accessor buffer data, or nullopt if accessor is invalid.
//
// glTF accessors are indirect: accessor -> bufferView -> buffer
// This function resolves the chain and returns a pointer to the actual data.
//
// defaultStride: used when bufferView doesn't specify byteStride (tightly packed data).
//                Should be sizeof(element), e.g. sizeof(float)*3 for VEC3.
inline std::optional<AccessorView> accessor_view(const CesiumGltf::Model& model,
    int32_t accessorIndex, size_t defaultStride)
{
    if (accessorIndex < 0 ||
        accessorIndex >= static_cast<int32_t>(model.accessors.size()))
    {
        return std::nullopt;
    }

    const auto& accessor = model.accessors[accessorIndex];

    if (accessor.bufferView < 0 ||
        accessor.bufferView >= static_cast<int32_t>(model.bufferViews.size()))
    {
        return std::nullopt;
    }

    const auto& bufferView = model.bufferViews[accessor.bufferView];

    if (bufferView.buffer < 0 ||
        bufferView.buffer >= static_cast<int32_t>(model.buffers.size()))
    {
        return std::nullopt;
    }

    const auto& buffer = model.buffers[bufferView.buffer];

    // Offset into buffer = bufferView offset + accessor offset within view
    const size_t offset = static_cast<size_t>(bufferView.byteOffset)
        + static_cast<size_t>(accessor.byteOffset);

    // Stride: bufferView may specify interleaved data, otherwise tightly packed
    const size_t stride =
        bufferView.byteStride.value_or(static_cast<int64_t>(defaultStride));

    return AccessorView{
        .data = buffer.cesium.data.data() + offset,
        .stride = stride,
        .count = static_cast<size_t>(accessor.count)
    };
}

} // namespace tiles3d::gltf
