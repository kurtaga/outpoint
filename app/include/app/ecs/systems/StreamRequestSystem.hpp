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
					if (streamable.status == StreamStatus::Idle)
					{
						const StreamResidency target = decideTarget(streamable);

						if (streamable.residency != target)
						{
							dispatcher.enqueue<StreamRequestEvent>(entity,
								streamable.residency, target, StreamRequestType::Load);

							streamable.status = StreamStatus::Loading;
						}
					}
				}
			);

			world.forEach<Renderable<PointCloud>, Streamable>(
				ecs::Exclude<InFrustum, InLod>{},
				[&](ecs::Entity entity, Renderable<PointCloud>& renderable,
					Streamable& streamable)
				{
					if (streamable.status == StreamStatus::Idle)
					{
						if (streamable.residency == StreamResidency::Gpu)
						{
							dispatcher.enqueue<StreamRequestEvent>(entity,
								StreamResidency::Gpu, StreamResidency::Cpu, StreamRequestType::Evict);
							
							streamable.status = StreamStatus::Evicting;
						}
					}
				}
			);

			world.forEach<Renderable<Mesh>, Streamable>(
				[&](ecs::Entity entity, Renderable<Mesh>& renderable, Streamable& streamable)
				{
					if (streamable.status == StreamStatus::Idle)
					{
						const StreamResidency target = decideTarget(streamable);

						if (streamable.residency != target)
						{
							dispatcher.enqueue<StreamRequestEvent>(entity,
								streamable.residency, target, StreamRequestType::Load);

							streamable.status = StreamStatus::Loading;
						}
					}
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
