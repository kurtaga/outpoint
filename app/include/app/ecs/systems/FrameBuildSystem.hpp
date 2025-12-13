#pragma once

#include <glm/glm.hpp>

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class FrameBuildSystem : public System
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
                    context.frameInput.camera = &rrc.get<Buffer<BufferUsage::Uniform>>(activeCamera.resource);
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


                    if (rrc.has<VramArray<BufferUsage::Vertex>>(renderable.geometry))
                    {
                        VramArray<BufferUsage::Vertex>& vramArray =
                            rrc.get<VramArray<BufferUsage::Vertex>>(renderable.geometry);

                        auto segmentOpt = vramCache.resolve(vramArray.vramId);

                        if (!segmentOpt)
                        {
                            return;
                        }

                        renderer::VramSegment* segment = *segmentOpt;
                        context.frameInput.items.push_back(FrameItem{
                            segment,
                            vramArray.count,
                            renderable.spacing,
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


                    if (rrc.has<GpuMesh>(renderable.geometry))
                    {
                        GpuMesh& gpuMesh = rrc.get<GpuMesh>(renderable.geometry);

                        auto verticesSegmentOpt = vramCache.resolve(gpuMesh.verticesVramId);
                        auto indicesSegmentOpt = vramCache.resolve(gpuMesh.indicesVramId);

                        if (!verticesSegmentOpt || !indicesSegmentOpt)
                        {
                            return;
                        }

                        renderer::VramSegment* verticesSegment = *verticesSegmentOpt;
                        renderer::VramSegment* indicesSegment = *indicesSegmentOpt;
                        context.frameInput.meshes.push_back(MeshItem{
                            verticesSegment,
                            indicesSegment,
                            gpuMesh.indicesCount,
                            rrc.get<Buffer<BufferUsage::Storage>>(renderable.transform)
                            });

                    }
                }
            );
        }
        
        std::string name() override { return "Frame build system"; }
    };
}