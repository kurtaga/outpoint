#pragma once

#include "renderer/Buffer.hpp"
#include "renderer/VramHeap.hpp"

#include "app/rrc/Representations.hpp"

namespace app
{
    struct PointDraw
    {
        renderer::VramSegment* points;
        size_t count;

        float spacing;

        Buffer<renderer::BufferUsage::Storage>& transform;
    };

    struct PointSubmission
    {
        std::vector<PointDraw> draws;

        float pointSize;
        float clodFactor;
    };
    
    struct MeshDraw
    {
        renderer::VramSegment* vertices;
        renderer::VramSegment* indices;
        size_t count;

        renderer::Texture& texture;
        renderer::Sampler& sampler;

        Buffer<renderer::BufferUsage::Storage>& transform;
    };

    struct MeshSubmission
    {
        std::vector<MeshDraw> draws;
    };
}

namespace renderer
{
    struct RenderSubmission
    {
        app::Buffer<renderer::BufferUsage::Uniform>* camera;

        app::PointSubmission point;
        app::MeshSubmission mesh;
    };
}