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

            // Cameras
            world.forEach<ActiveCamera>(
                [&](ecs::Entity entity, ActiveCamera& activeCamera)
                {
                    rrc.convert<CameraUniform, Buffer<BufferUsage::Uniform>>(activeCamera.resource, allocator);
                    context.submission.camera = &rrc.get<Buffer<BufferUsage::Uniform>>(activeCamera.resource);
                }
            );

            // Point clouds
            world.forEach<Renderable<PointCloud>, WorldTransform, InFrustum, InLod>(
                [&](ecs::Entity entity, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
                {
                    //if (world.hasComponent<Culled>(entity))
                    //{
                    //    return; // skip completely
                    //}

                    rrc.get<Matrix>(renderable.transform) = worldTransform.matrix;

                    if (!rrc.has<Buffer<BufferUsage::Storage>>(renderable.transform))
                    {
                        rrc.convert<Matrix, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);
                    }
                    rrc.convert<Matrix, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);


                    if (rrc.has<VramArray<BufferUsage::Vertex>>(renderable.resource))
                    {
                        VramArray<BufferUsage::Vertex>& vramArray =
                            rrc.get<VramArray<BufferUsage::Vertex>>(renderable.resource);

                        auto segmentOpt = vramCache.resolve(vramArray.vramId);

                        if (!segmentOpt)
                        {
                            return;
                        }

                        float spacing = rrc.has<CopcChunk>(renderable.resource) ?
                            rrc.get<CopcChunk>(renderable.resource).spacing : 1.0;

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
            world.forEach<Renderable<Mesh>, WorldTransform>(
                [&](ecs::Entity entity, Renderable<Mesh>& renderable, WorldTransform& worldTransform)
                {
                    rrc.get<Matrix>(renderable.transform) = worldTransform.matrix;

                    if (!rrc.has<Buffer<BufferUsage::Storage>>(renderable.transform))
                    {
                        rrc.convert<Matrix, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);
                    }
                    rrc.convert<Matrix, Buffer<BufferUsage::Storage>>(renderable.transform, allocator);


                    if (rrc.has<GpuMesh>(renderable.resource))
                    {
                        GpuMesh& gpuMesh = rrc.get<GpuMesh>(renderable.resource);

                        auto verticesSegmentOpt = vramCache.resolve(gpuMesh.verticesVramId);
                        auto indicesSegmentOpt = vramCache.resolve(gpuMesh.indicesVramId);

                        if (!verticesSegmentOpt || !indicesSegmentOpt)
                        {
                            return;
                        }

                        renderer::VramSegment* verticesSegment = *verticesSegmentOpt;
                        renderer::VramSegment* indicesSegment = *indicesSegmentOpt;
                        context.submission.mesh.draws.push_back(MeshDraw{
                            verticesSegment,
                            indicesSegment,
                            gpuMesh.indicesCount,
                            gpuMesh.texture,
                            gpuMesh.sampler,
                            rrc.get<Buffer<BufferUsage::Storage>>(renderable.transform)
                            });

                    }
                }
            );
        }
        
        std::string name() override { return "Frame build system"; }
    };
}