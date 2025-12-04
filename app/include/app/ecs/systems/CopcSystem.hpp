#pragma once

#include "core/Frustum.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
	class CopcSystem : public System
	{
    public:
        struct CopcInstance
        {
            core::CopcTilesetId tilesetId;
            std::unordered_map<core::CopcKey, ecs::Entity> keyToEntity;
        };

        void init(ecs::Services& services) override
        {
            std::cout << "subscribing" << std::endl;
            // Subscribe once
            services.get<ecs::Dispatcher>().subscribe<CopcLoadEvent, &CopcSystem::onCopcLoad>(*this);
        }

        void onCopcLoad(const CopcLoadEvent& event)
        {
            //auto& copc = services.get<core::Copc>();

            size_t tilesetId = event.copc->load(event.path);
            instances_.push_back(CopcInstance{ tilesetId });
        }

        bool lodCheck(double spacing, glm::vec3 tileCenter, const app::CameraUniform& cam)
        {
            float dist = glm::distance(tileCenter, cam.position);
            float pixelSize = spacing / dist; // approximate projected size
            float projectedSize = pixelSize * cam.focalLength.y;
            //std::cout << dist << ", " << cam.focal.y << ", " << projectedSize << std::endl;
            return projectedSize > 1.0f;          // or threshold per LOD level
        }

        void run(ecs::Services& services, Context& context) override
        {
            auto& dispatcher = services.get<ecs::Dispatcher>();

            dispatcher.dispatch<CopcLoadEvent>();

            auto& world = services.get<ecs::World>();
            auto& copc = services.get<core::Copc>();
            auto& rrc = services.get<rrc::Registry>();

            core::Frustum frustum =
                core::Frustum::fromViewProjection(context.camera.viewProjection);

            for (CopcInstance& instance : instances_)
            {
                core::CopcTileset& tileset = copc.tileset(instance.tilesetId);

                tileset.tryExpand(
                    [&](const core::CopcNode& page)
                    {
                        Trs t = computeCopcTransform(copc.tileset(instance.tilesetId));
                        core::AABB worldBbox = page.bbox;

                        Matrix tt;
                        convert(t, tt);

                        worldBbox.transform(tt.data);

                        bool shouldExpand = 
                            frustum.test(worldBbox) != core::FrustumTest::Outside
                            && lodCheck(page.spacing, worldBbox.center(), context.camera);

                        return shouldExpand;
                    }
                );

                tileset.forEachNew(
                    [&](const core::CopcNode& chunk)
                    {
                        ecs::Entity parent = world.root();

                        if (chunk.parentKey && instance.keyToEntity.contains(*chunk.parentKey))
                        {
                            parent = instance.keyToEntity[*chunk.parentKey]; // TODO: bad using []?
                        }

                        createTileEntity(world, rrc, chunk, tileset, parent, instance);
                    }
                );
            }
        }

        std::string name() override { return "Copc system"; }

    private:
        ecs::Entity createTileEntity(ecs::World& world, rrc::Registry& rrc, const core::CopcNode& node,
            const core::CopcTileset& tileset, ecs::Entity parent,
            CopcInstance& instance)
        {
            ecs::Entity entity = world.create(parent);
            instance.keyToEntity[node.key()] = entity;

            Trs localTrs;
            if (node.key().depth == 0)
                localTrs = computeCopcTransform(tileset);

            //auto worldTransform = rrc_.create<Transform, Matrix>();
            world.addComponent<LocalTransform>(entity, localTrs);
            world.addComponent<WorldTransform>(entity);
            world.addComponent<DirtyTransform>(entity);
            world.addComponent<LocalBbox>(entity, node.bbox);
            world.addComponent<WorldBbox>(entity);
            world.addComponent<DirtyBbox>(entity);

            auto geom = rrc.create<PointCloud, CopcChunk>(
                instance.tilesetId, node.key(), node.spacing);
            auto transformResurce = rrc.create<Transform, Matrix>();
            world.addComponent<Renderable<PointCloud>>(entity, geom, transformResurce,
                static_cast<float>(node.spacing));
            world.addComponent<Streamable>(entity);

            return entity;
        }

        Trs computeCopcTransform(const core::CopcTileset& tileset)
        {
            glm::mat4 zUpToYUpMat = glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(1, 0, 0));
            glm::quat zUpToYUpQuat = glm::quat_cast(zUpToYUpMat);

            Trs rotationTrs{ .rotation = zUpToYUpQuat };
            Trs translationTrs{ .translation = -tileset.rootCenter() };

            glm::mat4 base =
                glm::mat4_cast(rotationTrs.rotation) *
                glm::translate(glm::mat4(1.0f), translationTrs.translation);

            // Optional offset to lift the city above ground
            base = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 2500.0f, 0.0f)) * base;

            Trs finalTrs;
            convert(Matrix{ base }, finalTrs);

            return finalTrs;
            //return base;
        }

		std::vector<CopcInstance> instances_;
	};
}