// Interpolated point-cloud rendering (Schutz-style 3-pass blending): a depth
// pre-pass finds the nearest surface, an accumulate pass weight-blends the
// points within a depth band, and a normalize pass divides by the summed weight.
//
// NOTE: this is a textual include of PointCloudPlugin.cpp (inside namespace
// engine's anonymous namespace), not a standalone header. It relies on the
// shared helpers declared there: kernel_defines, VERTEX_BUFFER_LAYOUT,
// draw_points, PointCloudRenderSettingsGpu, RenderSettingsBindGroup.
#pragma once

struct AccumulateTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA16Float;

	graphics::CachedTexture cachedTexture;
};

struct AccumulateBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_depth",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Depth,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility =
					wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.minBindingSize = sizeof(PointCloudRenderSettingsGpu),
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct NormalizeBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = "point_cloud_accumulation",
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Float,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void prepare_accumulate_targets(entt::registry& registry)
{
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		const auto* settings = registry.try_get<PointCloudRenderSettings>(entity);
		if (view.viewport.isEmpty() || !settings ||
			!settings->interpolation.has_value())
		{
			continue;
		}

		registry.emplace_or_replace<AccumulateTarget>(entity, AccumulateTarget{
			.cachedTexture = textureCache.acquire({
				.label = "point_cloud_accumulate_target",
				.usage = wgpu::TextureUsage::RenderAttachment |
					wgpu::TextureUsage::TextureBinding,
				.width = view.viewport.widthPixels(),
				.height = view.viewport.heightPixels(),
				.depthOrArrayLayers = 1,
				.format = AccumulateTarget::FORMAT,
			}),
		});
	}
}

void prepare_accumulate_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, settingsBuffer, depth] :
		registry.view<graphics::ValueBuffer<PointCloudRenderSettingsGpu>,
		ViewDepthTarget>().each())
	{
		// Only interpolation-enabled views run the accumulate pass.
		if (!registry.all_of<AccumulateTarget>(entity))
		{
			continue;
		}

		auto* existing = registry.try_get<AccumulateBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == depth.cachedTexture.id)
		{
			continue;
		}

		registry.emplace_or_replace<AccumulateBindGroup>(entity,
			depth.cachedTexture.id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "point_cloud_depth",
				.layout = *pipelineCache.load(AccumulateBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = depth.cachedTexture.view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.buffer = static_cast<wgpu::Buffer>(settingsBuffer),
						.offset = 0,
						.size = sizeof(PointCloudRenderSettingsGpu),
					},
				},
			}));
	}
}

void prepare_normalize_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, accumulate] : registry.view<AccumulateTarget>().each())
	{
		auto* existing = registry.try_get<NormalizeBindGroup>(entity);
		if (existing &&
			existing->currentCachedTextureId == accumulate.cachedTexture.id)
		{
			continue;
		}

		registry.emplace_or_replace<NormalizeBindGroup>(entity,
			accumulate.cachedTexture.id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = "point_cloud_accumulation",
				.layout = *pipelineCache.load(NormalizeBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = accumulate.cachedTexture.view,
					},
				},
			}));
	}
}

graphics::RenderPipelineKeyDescriptor specialize_depth_pipeline(
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/point_cloud/interpolated/depth.wgsl"),
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_depth",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			PointCloudRenderSettingsBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			// Depth pre-pass reads only position (no colour).
			.buffers = {
				graphics::VertexBufferLayout{
					.stepMode = wgpu::VertexStepMode::Instance,
					.arrayStride = sizeof(Point),
					.attributes = {
						wgpu::VertexAttribute{
							.format = wgpu::VertexFormat::Float32x3,
							.offset = offsetof(Point, position),
							.shaderLocation = 0,
						},
					},
				},
			},
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
		},
		.depthStencilState = wgpu::DepthStencilState{
			.format = ViewDepthTarget::FORMAT,
			.depthWriteEnabled = true,
			.depthCompare = ViewDepthTarget::COMPARE,
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_accumulate_pipeline(
	entt::registry& registry, const PointKernel& kernel)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent(
				"engine://shaders/point_cloud/interpolated/accumulate.wgsl"),
		.defines = kernel_defines(kernel) };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_accumulate",
		.layout = { ViewBindGroup::LAYOUT, ObjectBindGroup::LAYOUT,
			AccumulateBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
			.buffers = { VERTEX_BUFFER_LAYOUT },
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{
					.format = AccumulateTarget::FORMAT,
					// Additive: sum weighted colours and weights across splats.
					.blend = wgpu::BlendState{
						.color = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::One,
							.dstFactor = wgpu::BlendFactor::One,
						},
						.alpha = {
							.operation = wgpu::BlendOperation::Add,
							.srcFactor = wgpu::BlendFactor::One,
							.dstFactor = wgpu::BlendFactor::One,
						},
					},
				},
			},
		},
	};
}

graphics::RenderPipelineKeyDescriptor specialize_normalize_pipeline(
	entt::registry& registry)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent(
				"engine://shaders/point_cloud/interpolated/normalize.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "point_cloud_normalize",
		.layout = { NormalizeBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{ .format = ViewColorTargets::FORMAT },
			},
		},
	};
}

void draw_interpolated(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, viewBindGroup, color, depth, settings, settingsBindGroup,
		accumulate, accumulateBindGroup, normalizeBindGroup, visibleEntities] :
		registry.view<ViewBindGroup, ViewColorTargets, ViewDepthTarget,
		PointCloudRenderSettings, PointCloudRenderSettingsBindGroup,
		AccumulateTarget, AccumulateBindGroup, NormalizeBindGroup,
		RenderVisibleEntities>().each())
	{
		// Depth pre-pass: nearest surface.
		wgpu::RenderPassEncoder depthPassEncoder = encoder.beginRenderPass({
			.label = "point_cloud_depth",
			.depthAttachment = wgpu::RenderPassDepthStencilAttachment{
				.view = depth.cachedTexture.view,
				.depthLoadOp = wgpu::LoadOp::Clear,
				.depthStoreOp = wgpu::StoreOp::Store,
				.depthClearValue = ViewDepthTarget::CLEAR_VALUE,
			},
			.timestampWrites = profiler
				? profiler->trackPass("point_cloud_depth")
				: std::nullopt,
		});

		depthPassEncoder.SetPipeline(*pipelineCache.load(
			specialize_depth_pipeline(registry, settings.kernel)));
		depthPassEncoder.SetBindGroup(0, viewBindGroup);
		depthPassEncoder.SetBindGroup(2, settingsBindGroup);

		draw_points(registry, depthPassEncoder, visibleEntities);

		depthPassEncoder.End();

		// Accumulate pass: weight-blend points within the depth band.
		wgpu::RenderPassEncoder accumulatePassEncoder =
			encoder.beginRenderPass({
				.label = "point_cloud_accumulate",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = accumulate.cachedTexture.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue = { 0.0, 0.0, 0.0, 0.0 },
					},
				},
				.timestampWrites = profiler
					? profiler->trackPass("point_cloud_accumulate")
					: std::nullopt,
			});

		accumulatePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_accumulate_pipeline(registry, settings.kernel)));
		accumulatePassEncoder.SetBindGroup(0, viewBindGroup);
		accumulatePassEncoder.SetBindGroup(2, accumulateBindGroup);

		draw_points(registry, accumulatePassEncoder, visibleEntities);

		accumulatePassEncoder.End();

		// Normalize pass: divide summed colour by summed weight.
		wgpu::RenderPassEncoder normalizePassEncoder = encoder.beginRenderPass({
			.label = "point_cloud_normalize",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = color.current().view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 },
				},
			},
			.timestampWrites = profiler ?
				profiler->trackPass("point_cloud_normalize") : std::nullopt,
		});

		normalizePassEncoder.SetPipeline(*pipelineCache.load(
			specialize_normalize_pipeline(registry)));
		normalizePassEncoder.SetBindGroup(0, normalizeBindGroup);

		normalizePassEncoder.Draw(3);

		normalizePassEncoder.End();
	}
}
