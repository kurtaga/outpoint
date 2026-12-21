#include "gltf/Gltf.hpp"

#include <cstdint>
#include <type_traits>
#include <utility>
#include <variant>

#include "engine/HierarchyPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"

namespace gltf
{

namespace // anonymous
{

// glTF is Y-up, the engine is Z-up.
constexpr glm::dmat4 Y_UP_TO_Z_UP{
	{1.0, 0.0, 0.0, 0.0},
	{0.0, 0.0, 1.0, 0.0},
	{0.0, -1.0, 0.0, 0.0},
	{0.0, 0.0, 0.0, 1.0},
};

void spawn_primitive(entt::registry& registry, const entt::entity root,
	const glm::dmat4& primitiveToRoot, LoadedGltfPrimitive primitive)
{
	const entt::entity entity = registry.create();
	registry.emplace<engine::LocalTransform>(
		entity, engine::LocalTransform{primitiveToRoot});
	registry.emplace<engine::Relation<engine::ChildOf>>(entity, root);
	registry.emplace<engine::LocalBounds>(
		entity, engine::LocalBounds{primitive.aabb});

	std::visit(
		[&]<typename Content>(Content&& content)
		{
			using Type = std::decay_t<Content>;

			if constexpr (std::is_same_v<Type, engine::Points>)
			{
				registry.emplace<engine::PointCloud>(
					entity, static_cast<std::uint32_t>(content.data.size()));
				registry.emplace<engine::Points>(entity, std::move(content));
			}
			else if constexpr (std::is_same_v<Type,
								   std::pair<engine::Gaussians,
									   std::optional<
										   engine::SphericalHarmonics>>>)
			{
				auto& [gaussians, sphericalHarmonics] = content;

				registry.emplace<engine::GaussianCloud>(
					entity, static_cast<std::uint32_t>(gaussians.data.size()));
				registry.emplace<engine::Gaussians>(
					entity, std::move(gaussians));
				if (sphericalHarmonics)
				{
					registry.emplace<engine::SphericalHarmonics>(
						entity, std::move(*sphericalHarmonics));
				}
			}
			else
			{
				static_assert(sizeof(Type) == 0,
					"Unhandled LoadedGltfContent alternative");
			}
		},
		std::move(primitive.content));
}

void spawn_node(entt::registry& registry, const entt::entity root,
	const glm::dmat4& parentToRoot, LoadedGltfNode& node)
{
	const glm::dmat4 nodeToRoot = parentToRoot * node.localToParent;

	if (node.mesh)
	{
		for (LoadedGltfPrimitive& primitive : node.mesh->primitives)
		{
			spawn_primitive(registry, root, nodeToRoot, std::move(primitive));
		}
	}

	for (LoadedGltfNode& child : node.children)
	{
		spawn_node(registry, root, nodeToRoot, child);
	}
}

} // anonymous namespace

entt::entity spawn(entt::registry& registry, LoadedGltfModel model)
{
	const entt::entity root = registry.create();
	registry.emplace<engine::LocalTransform>(
		root, engine::LocalTransform{Y_UP_TO_Z_UP});

	for (LoadedGltfNode& node : model.rootNodes)
	{
		spawn_node(registry, root, glm::dmat4{1.0}, node);
	}

	return root;
}

} // namespace gltf
