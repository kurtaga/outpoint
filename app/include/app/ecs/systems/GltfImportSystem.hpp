#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/GltfReader.hpp"
#include "renderer/SamplerCache.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"
#include "app/ecs/Events.hpp"

namespace app
{
    class GltfImportSystem : public System
    {
    public:
        void init(ecs::Services& services) override
        {
            services_ = &services;

            services.get<ecs::Dispatcher>()
                .subscribe<GltfImportEvent, &GltfImportSystem::onImport>(*this);
        }

        void run(ecs::Services& services, Context& context) override
        {
            // Just flush events
            services.get<ecs::Dispatcher>().dispatch<GltfImportEvent>();
        }

        std::string name() override { return "Gltf import system"; }

    private:
        void onImport(const GltfImportEvent& event)
        {
            auto& world = services_->get<ecs::World>();
            auto& rrc = services_->get<rrc::Registry>();

            // Load asset
            core::GltfAsset asset = core::GltfReader::read(event.path);

            ecs::Entity root = event.parent.isValid()
                ? event.parent
                : world.root();

            // Create shared image resources once
            std::vector<rrc::ResourceHandle<Image>> images;
            
            images.reserve(asset.images.size());
            for (const auto& img : asset.images)
            {
                Pixels pixels{
                    .width = static_cast<uint32_t>(img.width),
                    .height = static_cast<uint32_t>(img.height),
                    .format = PixelFormat::Rgba8Unorm,
                    .data = img.pixels
                };

                images.push_back(rrc.create<Image, Pixels>(pixels));
            }

            // Import default scene
            const auto& scene = asset.scenes.empty()
                ? core::GltfScene{}
                : asset.scenes[asset.defaultScene];

            for (int nodeIndex : scene.rootNodes)
            {
                importNode(nodeIndex, root, asset, world, rrc, images);
            }
        }

        // Recursive node import
        void importNode(int nodeIndex, ecs::Entity parent,
            const core::GltfAsset& asset, ecs::World& world, rrc::Registry& rrc, 
            const std::vector<rrc::ResourceHandle<Image>>& images)
        {
            const core::GltfNode& node = asset.nodes[nodeIndex];

            ecs::Entity entity = world.create(parent);

            // Transform
            Trs local{};
            local.translation = glm::vec3(0);
            local.rotation = node.rotation;
            //local.scale = node.scale;
            local.scale = glm::vec3(6360 * 2);

            world.addComponent<LocalTransform>(entity, local);
            world.addComponent<WorldTransform>(entity);
            world.addComponent<DirtyTransform>(entity);

            // Mesh
            if (node.meshIndex >= 0)
            {
                const auto& mesh = asset.meshes[node.meshIndex];

                for (const auto& primitive : mesh.primitives)
                {
                    ecs::Entity primEntity = world.create(entity);

                    // CPU geometry
                    Vector<MeshVertex> vertices;

                    vertices.data.resize(primitive.positions.size());
                    for (size_t i = 0; i < vertices.data.size(); ++i)
                    {
                        MeshVertex v{};
                        v.position = primitive.positions[i];

                        v.normal =
                            i < primitive.normals.size()
                            ? primitive.normals[i]
                            : glm::vec3(0, 1, 0);

                        v.uv =
                            i < primitive.uvs.size()
                            ? primitive.uvs[i]
                            : glm::vec2(0);

                        v.rgba = 0xFFFFFFFF;
                        vertices.data[i] = v;
                    }

                    auto verticesRes =
                        rrc.create<Vertices, Vector<MeshVertex>>(vertices);

                    auto indicesRes =
                        rrc.create<Indices, Vector<uint32_t>>(primitive.indices);

                    // Material / texture
                    rrc::ResourceHandle<Image> texture;

                    if (primitive.materialIndex >= 0)
                    {
                        const auto& mat =
                            asset.materials[primitive.materialIndex];

                        if (mat.baseColorTexture >= 0)
                        {
                            int imageIndex =
                                asset.textures[mat.baseColorTexture].imageIndex;
                            texture = images[imageIndex];
                        }
                    }

                    renderer::SamplerDesc sampler{
                        wgpu::AddressMode::Repeat,
                        wgpu::FilterMode::Linear
                    };

                    auto transform = rrc.create<Transform, Matrix4>();

                    world.addComponent<MeshModel>(
                        primEntity,
                        verticesRes,
                        indicesRes,
                        texture,
                        sampler,
                        transform
                    );

                    // Bounds
                    world.addComponent<LocalBbox>(primEntity,
                        core::AABB{ primitive.bboxMin, primitive.bboxMax });

                    world.addComponent<WorldBbox>(primEntity);
                    world.addComponent<DirtyBbox>(primEntity);

                    // Streaming
                    world.addComponent<Streamable>(primEntity,
                        StreamResidency::Cpu);
                }
            }

            // Children
            for (int child : node.children)
            {
                importNode(child, entity, asset, world, rrc, images);
            }
        }

        ecs::Services* services_ = nullptr;
    };
}