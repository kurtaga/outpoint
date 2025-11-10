#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/Frustum.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
	class LodSystem
	{
	public:
		LodSystem(ecs::World& world, rrc::Registry& rrc)
			: world_(world), rrc_(rrc)
		{
		}

		void update(const CameraState& camera)
		{
			world_.forEach<Renderable<PointCloud>, WorldBbox, InFrustum>(
				[&](ecs::Entity entity, Renderable<PointCloud>& renderable,
					WorldBbox& worldBbox)
				{
					CopcChunk& copcChunk = rrc_.get<CopcChunk>(renderable.geometry);

					bool predicate = testLod(copcChunk.spacing, worldBbox.bbox.center(), camera);

					if (predicate)
					{
						world_.addComponent<InLod>(entity);
					}
				}
			);
		}

		bool testLod(double spacing, glm::vec3 tileCenter, const app::CameraState& cam)
		{
			float dist = glm::distance(tileCenter, cam.translation);
			float pixelSize = spacing / dist; // approximate projected size
			float projectedSize = pixelSize * cam.focal.y;
			//std::cout << dist << ", " << cam.focal.y << ", " << projectedSize << std::endl;
			return projectedSize > 1.0f;          // or threshold per LOD level
		}

	private:
		ecs::World& world_;
		rrc::Registry& rrc_;

	};
}