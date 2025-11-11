#pragma once

#include "ecs/World.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"
#include "app/ecs/Events.hpp"

namespace app
{
	class StreamRequestSystem : public System
	{
	public:
		void run(ecs::Services& services, Context& context) override
		{
			auto& world = services.get<ecs::World>();
			auto& dispatcher = services.get<ecs::Dispatcher>();

			world.forEach<Renderable<PointCloud>, Streamable, InFrustum, InLod>(
				[&](ecs::Entity entity, Renderable<PointCloud>& renderable, Streamable& streamable)
				{
					if (streamable.status != StreamStatus::Idle)
					{
						return; // already streaming
					}

					StreamResidency target = decideTarget(streamable);

					if (target == streamable.residency)
					{
						return;
					}

					dispatcher.enqueue<StreamRequestEvent>(entity, target);

					streamable.status = StreamStatus::Loading;
				}
			);
		}

		std::string name() override { return "Stream request system"; }

	private:
		static StreamResidency decideTarget(const Streamable& streamable)
		{
			switch (streamable.residency)
			{
			case StreamResidency::None:
				return StreamResidency::Cpu;
			case StreamResidency::Disk:
				return StreamResidency::Cpu;
			case StreamResidency::Cpu:
				return StreamResidency::Gpu;
			default:
				return streamable.residency;
			}
		}
	};
}
