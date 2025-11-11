#pragma once

#include "rrc/Registry.hpp"
#include "core/Copc.hpp"
#include "core/TaskScheduler.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"
#include "app/ecs/Events.hpp"

namespace app
{
	class StreamSystem : public System
	{
	public:
		void init(ecs::Services& services)
		{
			auto& dispatcher = services.get<ecs::Dispatcher>();

			dispatcher.subscribe<StreamRequestEvent, &StreamSystem::onStreamRequest>(*this);

			services_ = &services;
		}

		void run(ecs::Services& services, Context& context) override
		{
			auto& dispatcher = services.get<ecs::Dispatcher>();

			dispatcher.dispatch<StreamRequestEvent>();
		}

		std::string name() override { return "Stream system"; }

	private:
		void onStreamRequest(const StreamRequestEvent& event)
		{
			// we can’t use services here directly, so we’ll store a pointer in init
			if (!services_)
				return;

			auto& world = services_->get<ecs::World>();
			auto& rrc = services_->get<rrc::Registry>();
			auto& scheduler = services_->get<core::TaskScheduler>();
			auto& copc = services_->get<core::Copc>();
			auto& vramCache = services_->get<renderer::VramCache>();
			auto& dispatcher = services_->get<ecs::Dispatcher>();

			if (!world.hasComponent<Streamable>(event.entity))
			{
				return;
			}

			auto& streamable = world.getComponent<Streamable>(event.entity);

			try
			{
				switch (event.target)
				{
				case StreamResidency::Cpu:
					streamToCpu(world, rrc, scheduler, copc, dispatcher, event.entity, streamable);
					break;

				case StreamResidency::Gpu:
					streamToGpu(world, rrc, vramCache, dispatcher, event.entity, streamable);
					break;

				default:
					break;
				}
			}
			catch (...)
			{
				dispatcher.enqueue<StreamFailedEvent>(event.entity, event.target);
				streamable.status = StreamStatus::Failed;
			}
		}

		void streamToCpu(ecs::World& world, rrc::Registry& rrc,
			core::TaskScheduler& scheduler, core::Copc& copc,
			ecs::Dispatcher& dispatcher, ecs::Entity entity,
			Streamable& streamable)
		{
			streamable.status = StreamStatus::Loading;

			if (!world.hasComponent<Renderable<PointCloud>>(entity))
				return;

			auto& renderable = world.getComponent<Renderable<PointCloud>>(entity);

			scheduler.run(
				[&, geom = renderable.geometry]()
				{
					rrc.convert<CopcChunk, Vector<Point>>(geom, copc);
				}
			)
			.onComplete(
				[&, e = entity]()
				{
					streamable.residency = StreamResidency::Cpu;
					streamable.status = StreamStatus::Idle;
					dispatcher.enqueue<StreamCompletedEvent>(e, StreamResidency::Cpu);
				}
			)
			.onError(
				[&, e = entity](std::exception_ptr)
				{
					streamable.status = StreamStatus::Failed;
					dispatcher.enqueue<StreamFailedEvent>(e, StreamResidency::Cpu);
				}
			);
		}

		void streamToGpu(ecs::World& world, rrc::Registry& rrc,
			renderer::VramCache& vramCache, ecs::Dispatcher& dispatcher,
			ecs::Entity entity, Streamable& streamable)
		{
			streamable.status = StreamStatus::Loading;

			if (!world.hasComponent<Renderable<PointCloud>>(entity))
			{
				return;
			}

			auto& renderable = world.getComponent<Renderable<PointCloud>>(entity);

			rrc.convert<Vector<Point>, VramArray<Vertex>>(renderable.geometry, vramCache);

			auto& gpuArray = rrc.get<VramArray<Vertex>>(renderable.geometry);
			vramCache.load(gpuArray.vramId);

			streamable.residency = StreamResidency::Gpu;
			streamable.status = StreamStatus::Idle;

			dispatcher.enqueue<StreamCompletedEvent>(entity, StreamResidency::Gpu);
		}

		ecs::Services* services_ = nullptr;

	};
}