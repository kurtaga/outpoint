#include "engine/RenderPlugin.hpp"

#include "core/Assert.hpp"
#include "core/Hash.hpp"
#include "renderer/WgpuInstance.hpp"
#include "renderer/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

namespace // anonymous
{

renderer::SurfaceWindowHandle native_to_agnostic_handle(
	platform::NativeWindowHandle native)
{
	return renderer::SurfaceWindowHandle{
#ifdef _WIN32
		.window = native.hwnd,
		.display = native.hinstance
#elif defined(__linux__)
		.window = reinterpret_cast<void*>(native.window),
		.display = native.display
#else
		// TODO: macOS support.
#endif
	};
}

void sync_windows(entt::registry& registry, entt::entity entity)
{
	registry.emplace<SyncTo<Render>>(entity);
}

void clear_temporaries(entt::registry& render)
{
	const auto& view = render.view<Temporary>();

	render.destroy(view.begin(), view.end());
}

void extract_windows(entt::registry& render, entt::registry*& main)
{
	const auto& view = main->view<Window>();
	for (auto [mainEntity, window] : view.each())
	{
		bool isPrimary = main->all_of<PrimaryWindow>(mainEntity);

		auto* synced =
			main->try_get<SyncedTo<Render>>(mainEntity);
		if (!synced)
		{
			continue;
		}

		platform::NativeWindowHandle nativeHandle =
			window.instance.nativeHandle();

		render.emplace_or_replace<ExtractedWindow>(
			synced->entity, ExtractedWindow{
			.agnosticHandle = native_to_agnostic_handle(nativeHandle),
			.width = window.instance.width(),
			.height = window.instance.height(),
			.isPrimary = isPrimary
		});
	}
}

void prepare_surfaces(entt::registry& render)
{
	auto& wgpu = render.ctx().get<renderer::WgpuInstance>();
	auto& device = render.ctx().get<renderer::Device>();

	const auto& view = render.view<ExtractedWindow>();
	for (auto [entity, exWindow] : view.each())
	{
		auto* windowSurface =
			render.try_get<WindowSurface>(entity);

		if (!windowSurface)
		{
			renderer::Surface surface{ wgpu, exWindow.agnosticHandle };

			surface.configure(device, renderer::SurfaceConfig{
				.width = exWindow.width, .height = exWindow.height });

			windowSurface = &render.emplace<WindowSurface>(entity,
				WindowSurface{ .surface = std::move(surface) });
		}
		else if (windowSurface->surface.width() != exWindow.width ||
			windowSurface->surface.height() != exWindow.height)
		{
			windowSurface->surface
				.resize(device, exWindow.width, exWindow.height);
		}

		// Color target (acquired from surface each frame).
		auto target = windowSurface->surface.acquireTarget();
		render.emplace_or_replace<FinalTarget>(entity,
			FinalTarget{
				.view = target.view,
				.format = target.format,
				.width = target.width,
				.height = target.height
			});
	}
}

void present_surfaces(entt::registry& render)
{
	const auto& view = render.view<WindowSurface, FinalTarget>();

	for (auto [entity, windowSurface, renderTarget] : view.each())
	{
		windowSurface.surface.present();
	}

	render.clear<FinalTarget>();
}

} // anonymous namespace

void RenderPlugin::build(Engine& engine)
{
	// Create render world.
	engine.addWorld<Render>();

	// Add stages.
	engine.addSchedule<Render, PreStartup>();
	engine.addSchedule<Render, Startup>();
	engine.addSchedule<Render, PostStartup>();
	engine.addSchedule<Render, Prepare>();
	engine.addSchedule<Render, Build>();
	engine.addSchedule<Render, Queue>();
	engine.addSchedule<Render, PreDraw>();
	engine.addSchedule<Render, Draw>();
	engine.addSchedule<Render, PostDraw>();
	engine.addSchedule<Render, Present>();

	// Order stages.
	engine.startupOrder<Render, PreStartup, Startup, PostStartup>();
	engine.order<Render, Prepare, Build, Queue, PreDraw, Draw, PostDraw, Present>();

	// Add extract infrastructure.
	engine.addPlugin(ExtractPlugin<Render, Extract>{});

	auto& mainRegistry = engine.registry<Main>();
	auto& renderRegistry = engine.registry<Render>();

	auto& wgpu = renderRegistry.ctx().emplace<renderer::WgpuInstance>();

	// FIXME: dropped compatible surface heuristic for adapter selection
	// due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	renderRegistry.ctx()
		.emplace<renderer::Device>(wgpu, renderer::DeviceDesc{});

	renderRegistry.ctx().emplace<SamplerCache>();
	renderRegistry.ctx().emplace<ShaderModuleCache>();
	renderRegistry.ctx().emplace<BindGroupLayoutCache>();
	renderRegistry.ctx().emplace<PipelineLayoutCache>();
	renderRegistry.ctx().emplace<RenderPipelineCache>();
	renderRegistry.ctx().emplace<ComputePipelineCache>();
	renderRegistry.ctx().emplace<TextureCache>();

	engine.addSystem<Render, Extract, &clear_temporaries>();


	if (engine.hasPlugin<WindowPlugin>())
	{
		OP_LOG_INFO("RenderPlugin in windowed mode");

		// Sync windows to render world on creation.
		mainRegistry.on_construct<Window>()
			.connect<&sync_windows>();

		// Window systems.
		engine.addSystem<Render, Extract, &extract_windows>();
		engine.addSystem<Render, Prepare, &prepare_surfaces>();
		engine.addSystem<Render, Present, &present_surfaces>();
	}
	else
	{
		OP_LOG_INFO("RenderPlugin in headless mode");
	}
}

namespace sampler
{

const renderer::Sampler& get(entt::registry& registry,
	const renderer::SamplerDesc& desc)
{
	std::size_t seed = 0;
	core::hash::field(seed, desc.addressU);
	core::hash::field(seed, desc.addressV);
	core::hash::field(seed, desc.addressW);
	core::hash::field(seed, desc.minFilter);
	core::hash::field(seed, desc.magFilter);
	core::hash::field(seed, desc.mipmapFilter);
	core::hash::field(seed, desc.lodMinClamp);
	core::hash::field(seed, desc.lodMaxClamp);
	core::hash::field(seed, desc.compare);
	core::hash::field(seed, desc.maxAnisotropy);
	const entt::id_type id = core::hash::fold_64_to_32(seed);

	auto& ctx = registry.ctx();
	auto& cache = ctx.get<SamplerCache>();

	if (!cache.contains(id))
	{
		cache.load(id, ctx.get<renderer::Device>(), desc);
	}

	return *cache[id];
}

} // namespace sampler

} // namespace engine
