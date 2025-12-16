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
		void onStreamRequest(const StreamRequestEvent& e)
		{
			if (!services_)
			{
				return;
			}

			auto& world = services_->get<ecs::World>();
			auto& rrc = services_->get<rrc::Registry>();
			auto& scheduler = services_->get<core::TaskScheduler>();
			auto& copc = services_->get<core::Copc>();
			auto& vramCache = services_->get<renderer::VramCache>();
			auto& allocator = services_->get<renderer::Allocator>();
			auto& dispatcher = services_->get<ecs::Dispatcher>();

			if (!world.hasComponent<Streamable>(e.entity))
			{
				return;
			}

			auto& streamable = world.getComponent<Streamable>(e.entity);

			try
			{
				switch (e.type)
				{
				case StreamRequestType::Load:
					handleLoad(e, world, rrc, scheduler, copc, vramCache, allocator,
						dispatcher, streamable);
					break;
				case StreamRequestType::Evict:
					handleEvict(e, world, rrc, vramCache, dispatcher, streamable);
					break;
				}
			}
			catch (const std::exception& ex)
			{
				std::cerr << "EXCEPTION: " << ex.what() << std::endl;

				streamable.status = StreamStatus::Failed;
				dispatcher.enqueue<StreamResultEvent>(e.entity, e.from, e.to, StreamResultType::Fail, ex.what());
			}
			catch (...)
			{
				streamable.status = StreamStatus::Failed;
				dispatcher.enqueue<StreamResultEvent>(e.entity, e.from, e.to, StreamResultType::Fail, "Unknown exception");
			}
		}

		void handleLoad(const StreamRequestEvent& event,
			ecs::World& world, rrc::Registry& rrc,
			core::TaskScheduler& scheduler, core::Copc& copc,
			renderer::VramCache& vramCache, renderer::Allocator& allocator,
			ecs::Dispatcher& dispatcher, Streamable& streamable)
		{
			switch (event.to)
			{
			case StreamResidency::Cpu:
				streamToCpu(world, rrc, scheduler, copc, dispatcher, event.entity, streamable);
				break;
			case StreamResidency::Gpu:
				streamToGpu(world, rrc, vramCache, allocator, dispatcher, event.entity, streamable);
				break;
			default:
				break;
			}
		}

		void handleEvict(const StreamRequestEvent& event,
			ecs::World& world, rrc::Registry& rrc,
			renderer::VramCache& vramCache, ecs::Dispatcher& dispatcher,
			Streamable& streamable)
		{
			switch (event.from)
			{
			case StreamResidency::Gpu:
				evictFromGpu(world, rrc, vramCache, dispatcher, event.entity, streamable);
				break;
			default:
				break;
			}
		}

		void streamToCpu(ecs::World& world, rrc::Registry& rrc,
			core::TaskScheduler& scheduler, core::Copc& copc,
			ecs::Dispatcher& dispatcher, ecs::Entity entity,
			Streamable& streamable)
		{
			if (!world.hasComponent<PointCloud>(entity))
				return;

			auto& renderable = world.getComponent<PointCloud>(entity);
			streamable.status = StreamStatus::Loading;

			if (rrc.has<CopcChunk>(renderable.points))
			{
				scheduler.run(
					[&, geom = renderable.points]()
					{
						rrc.convert<CopcChunk, Vector<Point>>(geom, copc);
					})
					.onComplete([&, e = entity]()
						{
							streamable.residency = StreamResidency::Cpu;
							streamable.status = StreamStatus::Idle;
							dispatcher.enqueue<StreamResultEvent>(e, StreamResidency::Disk, StreamResidency::Cpu, StreamResultType::Success);
						})
					.onError([&, e = entity](std::exception_ptr)
						{
							streamable.status = StreamStatus::Failed;
							dispatcher.enqueue<StreamResultEvent>(e, StreamResidency::Disk, StreamResidency::Cpu, StreamResultType::Fail);
						});
			}
			else if (rrc.has<File<Las>>(renderable.points))
			{
				scheduler.run(
					[&, geom = renderable.points]()
					{
						rrc.convert<File<Las>, Vector<Point>>(geom, core::LasReaderOptions{false, false});
					})
					.onComplete([&, e = entity]()
						{
							streamable.residency = StreamResidency::Cpu;
							streamable.status = StreamStatus::Idle;
							dispatcher.enqueue<StreamResultEvent>(e, StreamResidency::Disk, StreamResidency::Cpu, StreamResultType::Success);
						})
					.onError([&, e = entity](std::exception_ptr)
						{
							streamable.status = StreamStatus::Failed;
							dispatcher.enqueue<StreamResultEvent>(e, StreamResidency::Disk, StreamResidency::Cpu, StreamResultType::Fail);
						});
			}
		}

		void streamToGpu(ecs::World& world, rrc::Registry& rrc,
			renderer::VramCache& vramCache, renderer::Allocator& allocator, ecs::Dispatcher& dispatcher,
			ecs::Entity entity, Streamable& streamable)
		{

			if (world.hasComponent<PointCloud>(entity))
			{
				auto& renderable = world.getComponent<PointCloud>(entity);
				streamable.status = StreamStatus::Loading;

				rrc.convert<Vector<Point>, VramArray<Vertex>>(renderable.points, vramCache);

				auto& gpuArray = rrc.get<VramArray<Vertex>>(renderable.points);
				vramCache.load(gpuArray.vramId);

				streamable.residency = StreamResidency::Gpu;
				streamable.status = StreamStatus::Idle;

				dispatcher.enqueue<StreamResultEvent>(entity, StreamResidency::Cpu, StreamResidency::Gpu, StreamResultType::Success);
			} else if (world.hasComponent<MeshModel>(entity))
			{
				auto& renderable = world.getComponent<MeshModel>(entity);
				streamable.status = StreamStatus::Loading;

				rrc.convert<Vector<MeshVertex>, VramArray<BufferUsage::Vertex>>(renderable.vertices, vramCache);
				rrc.convert<Vector<uint32_t>, VramArray<BufferUsage::Index>>(renderable.indices, vramCache);
				rrc.convert<Pixels, Texture<TextureUsage::Binding>>(renderable.texture, allocator);

				auto& vertices = rrc.get<VramArray<BufferUsage::Vertex>>(renderable.vertices);
				vramCache.load(vertices.vramId);

				auto& indices = rrc.get<VramArray<BufferUsage::Index>>(renderable.indices);
				vramCache.load(indices.vramId);

				streamable.residency = StreamResidency::Gpu;
				streamable.status = StreamStatus::Idle;

				dispatcher.enqueue<StreamResultEvent>(entity, StreamResidency::Cpu, StreamResidency::Gpu, StreamResultType::Success);
			}
		}

		void evictFromGpu(ecs::World& world, rrc::Registry& rrc,
			renderer::VramCache& vramCache, ecs::Dispatcher& dispatcher,
			ecs::Entity entity, Streamable& streamable)
		{
			if (!world.hasComponent<PointCloud>(entity))
				return;

			auto& renderable = world.getComponent<PointCloud>(entity);
			streamable.status = StreamStatus::Evicting;

			auto& gpuArray = rrc.get<VramArray<Vertex>>(renderable.points);
			vramCache.unload(gpuArray.vramId);

			streamable.residency = StreamResidency::Cpu;
			streamable.status = StreamStatus::Idle;

			dispatcher.enqueue<StreamResultEvent>(entity, StreamResidency::Gpu, StreamResidency::Cpu, StreamResultType::Success);
		}

		ecs::Services* services_ = nullptr;
	};
}
