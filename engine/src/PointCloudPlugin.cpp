#include "engine/PointCloudPlugin.hpp"

#include <span>
#include <utility>

#include "graphics/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void upload_points(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, points] : registry.view<Points>().each())
	{
		if (points.data.empty())
		{
			continue;
		}

		graphics::Resource<wgpu::Buffer> buffer =
			device.createBuffer(wgpu::BufferDescriptor{
				.label = "points",
				.usage = wgpu::BufferUsage::Storage |
					wgpu::BufferUsage::CopyDst,
				.size = points.data.size() * sizeof(PointGpu),
			});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ points.data }));

		registry.emplace_or_replace<PointsBuffer>(entity, std::move(buffer),
			static_cast<std::uint32_t>(points.data.size()));
	}

	registry.clear<Points>();
}

} // anonymous namespace

void PointCloud::on_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<PointCloud>::value() });
}

void PointCloudPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PointCloudPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(PointCloudPlugin, VisibilityPlugin);
}

void PointCloudPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Render, Extract, extract::move<Points>);

	OP_ADD_SYSTEM(Render, Prepare, upload_points);
}

} // namespace engine