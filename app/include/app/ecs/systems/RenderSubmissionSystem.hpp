#pragma once

#include <glm/glm.hpp>

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class RenderSubmissionSystem : public System
    {
    public:

        void run(ecs::Services& services, Context& context) override
        {
            auto& settings = services.get<Settings>();
            auto& world = services.get<ecs::World>();
            auto& rrc = services.get<rrc::Registry>();
            auto& allocator = services.get<renderer::Allocator>();
            auto& vramCache = services.get<renderer::VramCache>();
            auto& samplerCache = services.get<renderer::SamplerCache>();

            // Cameras
            world.forEach<ActiveCamera>(
                [&](ecs::Entity entity, ActiveCamera& activeCamera)
                {
                    rrc.convert<CameraUniform, Buffer<BufferUsage::Uniform>>(activeCamera.resource, allocator);
                    context.submission.camera = &rrc.get<Buffer<BufferUsage::Uniform>>(activeCamera.resource);
                }
            );

            // Point clouds
            world.forEach<PointCloud, InFrustum, InLod>(
                [&](ecs::Entity entity, PointCloud& renderable)
                {
                    //if (world.hasComponent<Culled>(entity))
                    //{
                    //    return; // skip completely
                    //}

                    // Find nearest ancestor with WorldTransform
                    ecs::Entity t = entity;
                    while (!world.hasComponent<WorldTransform>(t))
                    {
                        t = world.getComponent<ecs::Parent>(t).entity;
                    }

                    auto& wt = world.getComponent<WorldTransform>(t);


                    rrc.get<Matrix4>(renderable.transform) = wt.matrix;

                    if (!rrc.has<Buffer<BufferUsage::Storage>>(renderable.transform))
                    {
                        rrc.convert<Matrix4, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);
                    }
                    rrc.convert<Matrix4, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);


                    if (rrc.has<VramArray<BufferUsage::Vertex>>(renderable.points))
                    {
                        VramArray<BufferUsage::Vertex>& vramArray =
                            rrc.get<VramArray<BufferUsage::Vertex>>(renderable.points);

                        auto segmentOpt = vramCache.resolve(vramArray.vramId);

                        if (!segmentOpt)
                        {
                            return;
                        }

                        float spacing = rrc.has<CopcChunk>(renderable.points) ?
                            rrc.get<CopcChunk>(renderable.points).spacing : 100.0;

                        renderer::VramSegment* segment = *segmentOpt;
                        context.submission.point.draws.push_back(PointDraw{
                            segment,
                            vramArray.count,
                            spacing,
                            rrc.get<Buffer<BufferUsage::Storage>>(renderable.transform)
                            });

                    }

                    world.removeComponent<InFrustum>(entity);
                    world.removeComponent<InLod>(entity);
                }
            );

            // Meshes
            world.forEach<MeshModel>(
                [&](ecs::Entity entity, MeshModel& renderable)
                {

                    // Find nearest ancestor with WorldTransform
                    ecs::Entity t = entity;
                    while (!world.hasComponent<WorldTransform>(t))
                    {
                        t = world.getComponent<ecs::Parent>(t).entity;
                    }

                    auto& wt = world.getComponent<WorldTransform>(t);

                    rrc.get<Matrix4>(renderable.transform) = wt.matrix;

                    if (!rrc.has<Buffer<BufferUsage::Storage>>(renderable.transform))
                    {
                        rrc.convert<Matrix4, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);
                    }
                    rrc.convert<Matrix4, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);

                    auto& vertices = rrc.get<VramArray<BufferUsage::Vertex>>(renderable.vertices);
                    auto& indices = rrc.get<VramArray<BufferUsage::Index>>(renderable.indices);
                    renderer::Texture* texture = nullptr;
                    if (renderable.texture)
                    {
                        texture = &rrc.get<Texture<TextureUsage::Binding>>(renderable.texture).texture;
                    }
                    size_t count = rrc.get<Vector<uint32_t>>(renderable.indices).data.size();

                    auto verticesSegmentOpt = vramCache.resolve(vertices.vramId);
                    auto indicesSegmentOpt = vramCache.resolve(indices.vramId);
                    
                    if (!verticesSegmentOpt || !indicesSegmentOpt)
                    {
                        return;
                    }

                    Sampler& sampler = samplerCache.getOrCreate(renderable.samplerDesc);

                    renderer::VramSegment* verticesSegment = *verticesSegmentOpt;
                    renderer::VramSegment* indicesSegment = *indicesSegmentOpt;
                    context.submission.mesh.draws.push_back(MeshDraw{
                        verticesSegment,
                        indicesSegment,
                        count,
                        texture,
                        sampler,
                        rrc.get<Buffer<BufferUsage::Storage>>(renderable.transform)
                        });


                }
            );
        }
        
        std::string name() override { return "Frame build system"; }
    };
}