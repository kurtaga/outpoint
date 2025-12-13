#pragma once

#include "renderer/Buffer.hpp"
#include "renderer/VramHeap.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
    struct FrameItem
    {
        // TODO: maybe custom Any class, more ergonomic than
        // std::variant
        renderer::VramSegment* geometry;
        size_t count;
        float spacing;
        Buffer<renderer::BufferUsage::Storage>& transform;
    };
    
    struct MeshItem
    {
        renderer::VramSegment* vertices;
        renderer::VramSegment* indices;
        size_t count;

        Buffer<renderer::BufferUsage::Storage>& transform;
    };
}

namespace renderer
{
    struct FrameInput
    {
        app::Buffer<renderer::BufferUsage::Uniform>* camera;

        std::vector<app::FrameItem> items;
        std::vector<app::MeshItem> meshes;

        float pointSize;
        float clodFactor;
    };
}