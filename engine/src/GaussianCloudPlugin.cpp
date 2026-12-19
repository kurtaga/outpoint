#include "engine/GaussianCloudPlugin.hpp"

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

void upload_spherical_harmonics(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, sphericalHarmonics] :
		registry.view<SphericalHarmonics>().each())
	{
		if (sphericalHarmonics.packedCoefficients.empty())
		{
			continue;
		}

		graphics::Resource<wgpu::Buffer> buffer =
			device.createBuffer(wgpu::BufferDescriptor{
				.label = "spherical_harmonics",
				.usage = wgpu::BufferUsage::Storage |
					wgpu::BufferUsage::CopyDst,
				.size = sphericalHarmonics.packedCoefficients.size() *
					sizeof(std::uint32_t),
			});

		device.writeBuffer(buffer, 0, std::as_bytes(
			std::span{ sphericalHarmonics.packedCoefficients }));

		registry.emplace_or_replace<SphericalHarmonicsBuffer>(entity,
			std::move(buffer), sphericalHarmonics.degree);
	}

	registry.clear<SphericalHarmonics>();
}

void upload_gaussians(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, gaussians] : registry.view<Gaussians>().each())
	{
		if (gaussians.data.empty())
		{
			continue;
		}

		graphics::Resource<wgpu::Buffer> buffer =
			device.createBuffer(wgpu::BufferDescriptor{
				.label = "gaussians",
				.usage = wgpu::BufferUsage::Storage |
					wgpu::BufferUsage::CopyDst,
				.size = gaussians.data.size() * sizeof(GaussianGpu),
			});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ gaussians.data }));

		registry.emplace_or_replace<GaussiansBuffer>(entity, std::move(buffer),
			static_cast<std::uint32_t>(gaussians.data.size()));
	}

	registry.clear<Gaussians>();
}

} // anonymous namespace

void GaussianCloud::on_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<Object>(entity);
	registry.emplace<VisibilityClass>(entity,
		VisibilityClass{ entt::type_hash<GaussianCloud>::value() });
}

void GaussianCloudPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GaussianCloudPlugin, ObjectPlugin);
	OP_REQUIRE_PLUGIN(GaussianCloudPlugin, VisibilityPlugin);
}

void GaussianCloudPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Render, Extract, extract::move<Gaussians>);
	OP_ADD_SYSTEM(Render, Extract, extract::move<SphericalHarmonics>);

	OP_ADD_SYSTEM(Render, Prepare, upload_gaussians);
	OP_ADD_SYSTEM(Render, Prepare, upload_spherical_harmonics);
}

} // namespace engine