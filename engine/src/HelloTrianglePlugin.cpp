#include "engine/HelloTrianglePlugin.hpp"

#include <array>

#include <webgpu/webgpu_cpp.h>

#include "core/Assert.hpp"
#include "math/Color.hpp"
#include "renderer/SingleBuffer.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineFamily.hpp"

namespace engine
{

namespace // anonymous
{

struct HelloUniform
{
	math::Color color;
};
static_assert(sizeof(HelloUniform) % 16 == 0);

struct HelloBindGroup
{
	renderer::BindGroup bindGroup;
};
constexpr entt::id_type HELLO_BIND_GROUP_ID =
	entt::type_hash<HelloBindGroup>::value();

struct HelloRenderPipelineFamily
{
	struct Key
	{
		wgpu::TextureFormat colorTargetFormat;
	};

	static entt::id_type hash(Key key)
	{
		std::size_t seed = 0;
		core::hash::field(seed, key.colorTargetFormat);

		return core::hash::fold_64_to_32(seed);
	}

	static RenderPipelineVariant specialize(Key key)
	{
		RenderPipelineVariant variant{
			.vertexShaderPath = "assets/shaders/hello_triangle/render.wgsl",
			.vertexEntryPoint = "vertex",
			.fragmentShaderPath = "assets/shaders/hello_triangle/render.wgsl",
			.fragmentEntryPoint = "fragment",
			.colorTargetStates = { { .format = key.colorTargetFormat } },
			.bindGroupLayoutIds = { HELLO_BIND_GROUP_ID },
			.label = "hello_triangle"
		};

		return variant;
	}
};

void init(entt::registry& registry, BindGroupLayoutCache& bindGroupLayouts)
{
	auto& device = registry.ctx().get<renderer::Device>();

	bindGroupLayouts.load(HELLO_BIND_GROUP_ID, device,
		renderer::BindGroupLayoutDesc{
			.entries = std::array<wgpu::BindGroupLayoutEntry, 1>{
				renderer::bgl::uniform(0, wgpu::ShaderStage::Fragment,
					sizeof(HelloUniform))
				}
		});

	auto& singleBuffer = registry.ctx()
		.emplace<renderer::SingleBuffer<HelloUniform>>(device,
			renderer::BufferUsage::Uniform);

	renderer::BindGroup bindGroup = device.createBindGroup(
		bindGroupLayouts[HELLO_BIND_GROUP_ID],
		renderer::BindGroupDesc{
			.entries = std::array<wgpu::BindGroupEntry, 1>{
				renderer::bg::buffer(0, singleBuffer.buffer(), 0,
					sizeof(HelloUniform))
			}
		});
	registry.ctx().emplace<HelloBindGroup>(std::move(bindGroup));
}

void upload(entt::registry& registry,
	renderer::SingleBuffer<HelloUniform>& singleBuffer)
{
	singleBuffer.set({ .color = math::Color::fromHex(0xFF0000) });
	singleBuffer.flush();
}

void draw_triangle(entt::registry& registry, RenderPipelineCache& pipelines,
	ShaderModuleCache& shaderModules, BindGroupLayoutCache& bindGroupLayouts,
	PipelineLayoutCache& layouts)
{
	auto& device = registry.ctx().get<renderer::Device>();

	for (auto [entity, colorTarget] :
		registry.view<FinalTarget>().each())
	{
		HelloRenderPipelineFamily::Key key{
			.colorTargetFormat = colorTarget.format };

		const renderer::RenderPipeline& pipeline =
			pipeline::get_or_create<HelloRenderPipelineFamily>(key, device,
				pipelines, shaderModules,bindGroupLayouts, layouts);

		auto encoder = device.createCommandEncoder("hello_triangle");

		wgpu::RenderPassColorAttachment colorAttachment{
			.view = colorTarget.view,
			.loadOp = wgpu::LoadOp::Clear,
			.storeOp = wgpu::StoreOp::Store,
		};
		wgpu::RenderPassDescriptor passDesc{
			.colorAttachmentCount = 1,
			.colorAttachments = &colorAttachment
		};

		wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);
		passEncoder.SetPipeline(pipeline.handle());
		passEncoder.SetBindGroup(0,
			registry.ctx().get<HelloBindGroup>().bindGroup.handle());
		passEncoder.Draw(3, 1, 0, 0);
		passEncoder.End();

		wgpu::CommandBuffer cmd = encoder.Finish();
		device.submit({ &cmd, 1 });
	}
}

} // anonymous namespace

void HelloTrianglePlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderPlugin>() &&
		"HelloTrianglePlugin requires RenderPlugin");
}

void HelloTrianglePlugin::build(Engine& engine)
{
	engine.addSystem<Render, Startup, &init>();
	engine.addSystem<Render, Prepare, &upload>();
	engine.addSystem<Render, Draw, &draw_triangle>();
}

} // namespace engine
