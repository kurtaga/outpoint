#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/CopcTileset.hpp"
#include "core/Frustum.hpp"

#include "app/scene/Components.hpp"

namespace app
{
	class CopcSystem
	{
    public:
        struct CopcInstance
        {
            core::CopcTilesetId tilesetId;
            std::unordered_map<core::CopcKey, ecs::Entity> keyToEntity;
        };

        CopcSystem(ecs::World& world, rrc::Registry& rrc, core::Copc& copc)
            : world_(world), rrc_(rrc), copc_(copc)
        {
        }

		void addInstance(const std::filesystem::path& path)
		{
			size_t tilesetId = copc_.load(path);

			instances_.push_back(CopcInstance{ tilesetId });
		}

        bool lodCheck(double spacing, glm::vec3 tileCenter, const app::CameraState& cam)
        {
            float dist = glm::distance(tileCenter, cam.translation);
            float pixelSize = spacing / dist; // approximate projected size
            float projectedSize = pixelSize * cam.focal.y;
            //std::cout << dist << ", " << cam.focal.y << ", " << projectedSize << std::endl;
            return projectedSize > 5.0f;          // or threshold per LOD level
        }

        void update(const CameraState& cameraState)
        {
            core::Frustum frustum =
                core::Frustum::fromViewProjection(cameraState.viewProjection);

            for (CopcInstance& instance : instances_)
            {
                core::CopcTileset& tileset = copc_.tileset(instance.tilesetId);

                tileset.tryExpand(
                    [&](const core::CopcNode& page)
                    {
                        glm::mat4 t = computeCopcTransform(copc_.tileset(instance.tilesetId));
                        core::AABB worldBbox = page.bbox;
                        worldBbox.transform(t);

                        return frustum.classify(worldBbox) != core::FrustumIntersection::Outside
                            && lodCheck(page.spacing, worldBbox.center(), cameraState);
                    }
                );

                tileset.forEachNew(
                    [&](const core::CopcNode& chunk)
                    {
                        ecs::Entity parent = world_.root();

                        if (chunk.parentKey && instance.keyToEntity.contains(*chunk.parentKey))
                        {
                            parent = instance.keyToEntity[*chunk.parentKey];
                        }

                        createTileEntity(chunk, tileset, parent, instance);
                    }
                );
            }
        }

    private:
        ecs::Entity createTileEntity(const core::CopcNode& node,
            const core::CopcTileset& tileset, ecs::Entity parent,
            CopcInstance& instance)
        {
            ecs::Entity entity = world_.create(parent);
            instance.keyToEntity[node.key()] = entity;

            Matrix localMatrix;
            if (node.key().depth == 0)
                localMatrix.data = computeCopcTransform(tileset);

            auto worldTransform = rrc_.create<Transform, Matrix>();
            world_.addComponent<LocalTransform>(entity, Trs{}, localMatrix, false);
            world_.addComponent<WorldTransform>(entity, worldTransform);
            world_.addComponent<LocalBbox>(entity, node.bbox);
            world_.addComponent<WorldBbox>(entity);

            auto geom = rrc_.create<PointCloud, CopcChunk>(
                instance.tilesetId, node.key(), node.spacing);
            world_.addComponent<Renderable<PointCloud>>(entity, geom);
            world_.addComponent<Streamable>(entity);

            return entity;
        }

        glm::mat4 computeCopcTransform(const core::CopcTileset& tileset)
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

            return base;
        }

        ecs::World& world_;
        rrc::Registry& rrc_;
		core::Copc& copc_;

		std::vector<CopcInstance> instances_;
	};
}