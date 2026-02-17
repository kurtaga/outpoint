#pragma once

#include <functional>
#include <vector>

#include "renderer/Device.hpp"
#include "renderer/Surface.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderGraphTexture.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct RenderGraphCallbacks
{
	using BuildFn = std::function<void(renderer::RenderGraph&, renderer::RenderGraphResource)>;
	std::vector<BuildFn> builders;
};

struct RenderGraphPlugin
{
	void build(Engine& engine)
	{
		auto& renderWorld = engine.renderWorld;
		renderWorld.ctx().emplace<RenderGraphCallbacks>();

		engine.addSystem<Stage::Draw>([&]() {
			auto* surface = renderWorld.ctx().find<renderer::Surface>();
			if (!surface)
			{
				return;
			}

			auto& device = renderWorld.ctx().get<renderer::Device>();

			renderer::RenderGraph graph{ device };

			auto backbuffer = graph.importResource("backbuffer",
				renderer::RenderGraphTexture{ .view = surface->acquireTarget().view });

			auto& callbacks = renderWorld.ctx().get<RenderGraphCallbacks>();
			for (auto& builder : callbacks.builders)
			{
				builder(graph, backbuffer);
			}

			graph.compile();

			graph.execute();

			surface->present();
		});
	}
};

} // namespace engine
