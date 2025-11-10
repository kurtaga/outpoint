#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/TaskScheduler.hpp"
#include "core/Copc.hpp"
#include "renderer/VramCache.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
	class StreamSystem
	{
	public:
		StreamSystem(ecs::World& world, rrc::Registry& rrc,
			core::TaskScheduler& scheduler, core::Copc& copc,
			renderer::VramCache& vramCache)
			: world_(world), rrc_(rrc), scheduler_(scheduler),
			copc_(copc), vramCache_(vramCache)
		{
		}

		void update()
		{
			world_.forEach<Renderable<PointCloud>, Streamable, InFrustum, InLod>(
				[&](ecs::Entity entity, Renderable<PointCloud>& renderable,
					Streamable& streamable)
				{
					if (!streamable.isIdle())
					{
						return;
					}

					if (streamable.shouldStreamIn(StreamTarget::Cpu))
					{
						streamToCpu(renderable, streamable);
					}
					else if (streamable.shouldStreamIn(StreamTarget::Gpu))
					{
						streamToGpu(renderable, streamable);
					}
					else if (streamable.shouldStreamOut(StreamTarget::Gpu))
					{
						// TODO
					}
				}
			);
		}

		void streamToCpu(Renderable<PointCloud>& renderable, Streamable& streamable)
		{
			streamable.status = StreamStatus::Streaming;

			scheduler_.run(
				[&]()
				{
					rrc_.convert<CopcChunk, Vector<Point>>(renderable.geometry, copc_);
				}
			)
			.onComplete(
				[&]()
				{
					streamable.current |= StreamTarget::Cpu;
					streamable.status = StreamStatus::Idle;
				}
			)
			.onError(
				[&](std::exception_ptr)
				{
					streamable.status = StreamStatus::Failed;
					std::cerr << "Error while streaming COPC\n";
				}
			);
		}

		void streamToGpu(Renderable<PointCloud>& renderable, Streamable& streamable)
		{
			streamable.status = StreamStatus::Streaming;

			rrc_.convert<Vector<Point>, VramArray<Vertex>>(renderable.geometry, vramCache_);

			auto& gpuArray = rrc_.get<VramArray<Vertex>>(renderable.geometry);
			vramCache_.load(gpuArray.vramId);

			streamable.current |= StreamTarget::Gpu;
			streamable.status = StreamStatus::Idle;
		}

	private:
		ecs::World& world_;
		rrc::Registry& rrc_;
		core::TaskScheduler& scheduler_;
		core::Copc& copc_;
		renderer::VramCache& vramCache_;
	};
}