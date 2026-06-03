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

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/transform.hpp>
#include <CesiumGltf/Model.h>

namespace tiles3d::gltf
{

// Returns the active scene index for a glTF model.
// glTF models can contain multiple scenes. The model.scene field specifies
// which one to use by default.
inline int32_t active_scene_index(const CesiumGltf::Model& model)
{
    if (model.scene >= 0
        && model.scene < static_cast<int32_t>(model.scenes.size()))
    {
        return model.scene;
    }

    // If not set (-1), we default to scene 0.
    if (!model.scenes.empty())
    {
        return 0;
    }

    // Returns -1 if the model has no scenes at all.
    return -1;
}

// Computes a node's local transform matrix.
// glTF nodes can specify transform as either:
// 1. A 4x4 matrix directly (16 doubles)
// 2. Separate Translation, Rotation (quaternion), Scale components
// If neither is specified, returns identity matrix.
inline glm::dmat4 node_local_matrix(const CesiumGltf::Node& node)
{
    // Prefer explicit matrix if provided
    if (node.matrix.size() == 16)
    {
        const auto& m = node.matrix;
        return glm::dmat4(
            m[0], m[1], m[2], m[3],
            m[4], m[5], m[6], m[7],
            m[8], m[9], m[10], m[11],
            m[12], m[13], m[14], m[15]
        );
    }

    // Otherwise compose from TRS components
    glm::dvec3 t{ 0.0 };
    glm::dquat r{ 1.0, 0.0, 0.0, 0.0 }; // w, x, y, z (identity)
    glm::dvec3 s{ 1.0 };

    if (node.translation.size() == 3)
    {
        t = { node.translation[0], node.translation[1],
            node.translation[2] };
    }

    if (node.scale.size() == 3)
    {
        s = { node.scale[0], node.scale[1], node.scale[2] };
    }

    if (node.rotation.size() == 4)
    {
        // glTF quaternion is [x, y, z, w], while
        // glm::dquat constructor is (w, x, y, z).
        r = { node.rotation[3], node.rotation[0], node.rotation[1],
            node.rotation[2] };
    }

    return glm::translate(glm::dmat4{ 1.0 }, t)
        * glm::mat4_cast(r)
        * glm::scale(glm::dmat4{ 1.0 }, s);
}

// Recursively traverses the node tree starting from nodeIndex.
// Calls visit(nodeIndex, node, worldMatrix) for each node.
// worldMatrix is the accumulated transform from root to current node.
template <typename Fn>
void traverse_nodes(const CesiumGltf::Model& model, int32_t nodeIndex,
    const glm::dmat4& parentMatrix, Fn&& visit)
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int32_t>(model.nodes.size()))
    {
        return;
    }

    const CesiumGltf::Node& node = model.nodes[nodeIndex];
    const glm::dmat4 worldMatrix = parentMatrix * node_local_matrix(node);

    visit(nodeIndex, node, worldMatrix);

    for (int32_t childIndex : node.children)
    {
        traverse_nodes(model, childIndex, worldMatrix, visit);
    }
}

// Traverses all primitives in a glTF model.
// Handles scene selection (with fallback to node 0 for cesium-native .pnts files).
// Calls visit(primitive, worldMatrix) for each primitive found.
// worldMatrix is the accumulated transform from root to the primitive's node.
template <typename Fn>
void traverse_primitives(const CesiumGltf::Model& model, Fn&& visit)
{
    // Determine root nodes from active scene.
    std::vector<int32_t> rootNodes;

    const int32_t sceneIndex = active_scene_index(model);
    if (sceneIndex >= 0)
    {
        const auto& scene = model.scenes[sceneIndex];
        rootNodes.assign(scene.nodes.begin(), scene.nodes.end());
    }
    else if (!model.nodes.empty())
    {
        // No scene defined - fallback to node 0.
        // Common for cesium-native converted .pnts files.
        rootNodes.push_back(0);
    }

    for (const int32_t rootNodeIndex : rootNodes)
    {
        traverse_nodes(model, rootNodeIndex, glm::dmat4{1.0},
            [&](int32_t /*nodeIndex*/, const CesiumGltf::Node& node,
                const glm::dmat4& worldMatrix)
            {
                if (node.mesh < 0 || node.mesh >= static_cast<int32_t>(model.meshes.size()))
                {
                    return;
                }

                const CesiumGltf::Mesh& mesh = model.meshes[node.mesh];
                for (const auto& primitive : mesh.primitives)
                {
                    visit(primitive, worldMatrix);
                }
            });
    }
}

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
