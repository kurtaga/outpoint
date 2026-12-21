#include "gltf/Gltf.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/packing.hpp>

#include <CesiumGltf/Accessor.h>
#include <CesiumGltf/AccessorUtility.h>
#include <CesiumGltf/AccessorView.h>
#include <CesiumGltf/ExtensionKhrGaussianSplatting.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltfReader/GltfReader.h>
#include <CesiumGltfReader/Library.h>

#include "core/Log.hpp"
#include "math/Color.hpp"

namespace gltf
{

namespace // anonymous
{

std::optional<std::int32_t> accessor_index(
	const CesiumGltf::MeshPrimitive& primitive, std::string_view attribute)
{
	const auto it = primitive.attributes.find(std::string(attribute));

	if (it == primitive.attributes.end() || it->second < 0)
	{
		return std::nullopt;
	}

	return it->second;
}

// A glTF accessor describes the data (its type, count, where it lives).
// CesiumGltf::AccessorView is what actually reads elements out of it.
// A missing attribute yields an invalid AccessorView,
// so callers check status().
template<typename T>
CesiumGltf::AccessorView<T> accessor_view(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive, std::string_view attribute)
{
	const std::optional<std::int32_t> index =
		accessor_index(primitive, attribute);

	return index ? CesiumGltf::AccessorView<T>(model, *index)
				 : CesiumGltf::AccessorView<T>{};
}

std::int64_t accessor_size(const CesiumGltf::PositionAccessorType& view)
{
	return std::visit(
		[](const auto& accessorView) -> std::int64_t
		{
			return accessorView.size();
		},
		view);
}

// TODO: currently unused as accessor's min and max don't account for
// certain things like quantization.
// GlTF exporters can also lie.
// So we compute AABB manually, from all decoded positions (loop again).
// I believe also other engines do this, however this needs to be studied more.
// double normalized_scale(const std::int32_t componentType)
// {
// 	switch (componentType)
// 	{
// 	case CesiumGltf::Accessor::ComponentType::BYTE:
// 		return 1.0 / 127.0;
// 	case CesiumGltf::Accessor::ComponentType::UNSIGNED_BYTE:
// 		return 1.0 / 255.0;
// 	case CesiumGltf::Accessor::ComponentType::SHORT:
// 		return 1.0 / 32767.0;
// 	case CesiumGltf::Accessor::ComponentType::UNSIGNED_SHORT:
// 		return 1.0 / 65535.0;
// 	default:
// 		// FLOAT and UNSIGNED_INT are not allowed to be normalized.
// 		return 1.0;
// 	}
// }
//
// std::optional<math::Aabb<float>> read_aabb(const CesiumGltf::Model& model,
// 	const CesiumGltf::MeshPrimitive& primitive)
// {
// 	const std::optional<std::int32_t> accessorIndex =
// 		accessor_index(primitive, "POSITION");
// 	if (!accessorIndex ||
// 		*accessorIndex >= static_cast<std::int32_t>(model.accessors.size()))
// 	{
// 		return std::nullopt;
// 	}
//
// 	const CesiumGltf::Accessor& accessor = model.accessors[*accessorIndex];
// 	if (accessor.min.size() < 3 || accessor.max.size() < 3)
// 	{
// 		return std::nullopt;
// 	}
//
// 	const double scale = accessor.normalized
// 		? normalized_scale(accessor.componentType)
// 		: 1.0;
//
// 	return math::Aabb<float>::fromMinMax(
// 		glm::vec3(glm::dvec3(accessor.min[0], accessor.min[1],
// 			accessor.min[2]) * scale),
// 		glm::vec3(glm::dvec3(accessor.max[0], accessor.max[1],
// 			accessor.max[2]) * scale));
// }

template<typename T, typename Projection>
std::optional<math::Aabb<float>> compute_aabb(
	const std::vector<T>& data, Projection projection)
{
	return math::Aabb<float>::fromPoints(
		data | std::views::transform(projection));
}

// FIXME: currently discarding that accessors can return std::nullopt,
// and just assuming they return the value in all these load_* functions.
// We use .value() so that std::bad_optional_access is thrown.
// Without .value() we would just get undefined behaviour.
// Probably smart to check out how cesium-unreal handles this.
engine::Points load_points(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);

	const std::int64_t count = accessor_size(positionView);

	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	engine::Points points;

	points.data.reserve(static_cast<std::size_t>(count));
	for (std::int64_t i = 0; i < count; i++)
	{
		const std::optional<glm::dvec3> position =
			std::visit(CesiumGltf::PositionFromAccessor{i}, positionView);

		const std::optional<glm::dvec4> color =
			std::visit(CesiumGltf::ColorFromAccessor{i}, colorView);
		const auto floatColor = static_cast<glm::vec4>(color.value());

		points.data.push_back(engine::PointGpu{
			.position = glm::vec3(position.value()),
			.packedColor =
				math::Color{
					.r = floatColor.x,
					.g = floatColor.y,
					.b = floatColor.z,
					.a = floatColor.w,
				}
					.pack(),
		});
	}

	return points;
}

engine::Gaussians load_gaussians(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);
	const std::int64_t count = accessor_size(positionView);

	const CesiumGltf::AccessorView<glm::vec3> scaleView =
		accessor_view<glm::vec3>(
			model, primitive, "KHR_gaussian_splatting:SCALE");

	const std::optional<std::int32_t> rotationIndex =
		accessor_index(primitive, "KHR_gaussian_splatting:ROTATION");
	const CesiumGltf::QuaternionAccessorType rotationView =
		CesiumGltf::getQuaternionAccessorView(model, rotationIndex.value());

	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	engine::Gaussians gaussians;

	gaussians.data.reserve(static_cast<std::size_t>(count));
	for (std::int64_t i = 0; i < count; i++)
	{
		const std::optional<glm::dvec3> position =
			std::visit(CesiumGltf::PositionFromAccessor{i}, positionView);

		const std::optional<glm::vec3> scale =
			scaleView.status() == CesiumGltf::AccessorViewStatus::Valid &&
				i < scaleView.size()
			? std::optional(scaleView[i])
			: std::nullopt;

		const std::optional<glm::dquat> rotation =
			std::visit(CesiumGltf::QuaternionFromAccessor{i}, rotationView);

		const std::optional<glm::dvec4> color =
			std::visit(CesiumGltf::ColorFromAccessor{i}, colorView);
		const glm::vec4 floatColor = static_cast<glm::vec4>(color.value());

		gaussians.data.push_back(engine::GaussianGpu{
			.position = glm::vec3(position.value()),
			.packedColor =
				math::Color{
					.r = floatColor.x,
					.g = floatColor.y,
					.b = floatColor.z,
					.a = floatColor.w,
				}
					.pack(),
			.scale = scale.value(),
			.rotation = glm::quat(rotation.value()),
		});
	}

	return gaussians;
}

// The glTF attribute name for one spherical harmonic coefficient
// (e.g. "KHR_gaussian_splatting:SH_DEGREE_2_COEF_4").
std::string spherical_harmonics_attribute(
	std::uint32_t degree, std::uint32_t coefficientIndex)
{
	return std::format("KHR_gaussian_splatting:SH_DEGREE_{}_COEF_{}", degree,
		coefficientIndex);
}

// TODO: there is a bug in cesium-native itself in how it decodes SPZ
// spherical harmonics.
std::optional<engine::SphericalHarmonics> load_spherical_harmonics(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive,
	const std::int64_t count)
{
	std::uint32_t degree = 0;
	for (std::uint32_t d = 1; d <= 3; d++)
	{
		if (primitive.attributes.contains(spherical_harmonics_attribute(d, 0)))
		{
			degree = d;
		}
	}

	if (degree == 0)
	{
		// cesium-native already decodes degree 0 coefficient into color
		// (see load_gaussians)-
		// No higher degree spherical harmonics to load.
		return std::nullopt;
	}

	std::vector<CesiumGltf::AccessorView<glm::vec3>> coefficientViews;
	for (std::uint32_t d = 1; d <= degree; d++)
	{
		for (std::uint32_t coefficientIndex = 0; coefficientIndex <
			engine::spherical_harmonics::coefficient_count_in_degree(d);
			coefficientIndex++)
		{
			coefficientViews.push_back(accessor_view<glm::vec3>(model,
				primitive, spherical_harmonics_attribute(d, coefficientIndex)));
		}
	}

	engine::SphericalHarmonics sphericalHarmonics;
	sphericalHarmonics.degree = degree;

	sphericalHarmonics.packedCoefficients.reserve(
		static_cast<std::size_t>(count) * 2 *
		engine::spherical_harmonics::coefficient_count(degree));
	for (std::int64_t i = 0; i < count; i++)
	{
		for (const CesiumGltf::AccessorView<glm::vec3>& coefficientView :
			coefficientViews)
		{
			const std::optional<glm::vec3> coefficient =
				coefficientView.status() ==
						CesiumGltf::AccessorViewStatus::Valid &&
					i < coefficientView.size()
				? std::optional<glm::vec3>(coefficientView[i])
				: std::nullopt;
			const glm::vec3 coefficientValue = coefficient.value();

			sphericalHarmonics.packedCoefficients.push_back(glm::packHalf2x16(
				glm::vec2(coefficientValue.x, coefficientValue.y)));
			sphericalHarmonics.packedCoefficients.push_back(
				glm::packHalf2x16(glm::vec2(coefficientValue.z, 0.0f)));
		}
	}

	return sphericalHarmonics;
}

std::optional<LoadedGltfPrimitive> load_primitive(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	if (primitive.mode != CesiumGltf::MeshPrimitive::Mode::POINTS)
	{
		// Skip unsupported primitive modes (triangles, lines, ...)
		// gracefully rather than asserting.
		OP_LOG_WARN("glTF primitive unsupported mode {}",
			static_cast<int>(primitive.mode));
		return std::nullopt;
	}

	if (primitive.getExtension<CesiumGltf::ExtensionKhrGaussianSplatting>())
	{
		// Gaussian Splat primitive.

		engine::Gaussians gaussians = load_gaussians(model, primitive);

		const std::optional<math::Aabb<float>> aabb =
			compute_aabb(gaussians.data, &engine::GaussianGpu::position);
		if (!aabb)
		{
			return std::nullopt;
		}

		std::optional<engine::SphericalHarmonics> sphericalHarmonics =
			load_spherical_harmonics(model, primitive,
				static_cast<std::int64_t>(gaussians.data.size()));

		return LoadedGltfPrimitive{
			.content =
				std::pair{
					std::move(gaussians),
					std::move(sphericalHarmonics),
				},
			.aabb = *aabb,
		};
	}
	else
	{
		// Point cloud primitive.

		engine::Points points = load_points(model, primitive);

		const std::optional<math::Aabb<float>> aabb =
			compute_aabb(points.data, &engine::PointGpu::position);
		if (!aabb)
		{
			return std::nullopt;
		}

		return LoadedGltfPrimitive{
			.content = std::move(points),
			.aabb = *aabb,
		};
	}
}

LoadedGltfMesh load_mesh(
	const CesiumGltf::Model& model, const std::int32_t meshIndex)
{
	LoadedGltfMesh loadedMesh;
	for (const CesiumGltf::MeshPrimitive& primitive :
		model.meshes[meshIndex].primitives)
	{
		if (std::optional<LoadedGltfPrimitive> loaded =
				load_primitive(model, primitive))
		{
			loadedMesh.primitives.push_back(std::move(*loaded));
		}
	}

	return loadedMesh;
}

glm::dmat4 read_local_to_parent(const CesiumGltf::Node& node)
{
	const glm::dmat4 matrix = node.matrix.size() == 16
		? glm::make_mat4(node.matrix.data())
		: glm::dmat4{1.0};

	glm::dmat4 localToParent{1.0};
	if (node.translation.size() == 3)
	{
		localToParent = glm::translate(localToParent,
			glm::dvec3(
				node.translation[0], node.translation[1], node.translation[2]));
	}
	if (node.rotation.size() == 4)
	{
		// glTF quaternion order convention is scalar-last (x, y, z, w),
		// while glm::dquat ctor is scalar-first (w, x, y, z).
		localToParent *= glm::mat4_cast(glm::dquat(node.rotation[3],
			node.rotation[0], node.rotation[1], node.rotation[2]));
	}
	if (node.scale.size() == 3)
	{
		localToParent = glm::scale(localToParent,
			glm::dvec3(node.scale[0], node.scale[1], node.scale[2]));
	}

	return matrix * localToParent;
}

LoadedGltfNode load_node(
	const CesiumGltf::Model& model, const std::int32_t nodeIndex)
{
	const CesiumGltf::Node& node = model.nodes[nodeIndex];

	LoadedGltfNode loadedNode;
	loadedNode.localToParent = read_local_to_parent(node);

	if (node.mesh >= 0 &&
		node.mesh < static_cast<std::int32_t>(model.meshes.size()))
	{
		loadedNode.mesh = load_mesh(model, node.mesh);
	}

	for (const std::int32_t childIndex : node.children)
	{
		if (childIndex >= 0 &&
			childIndex < static_cast<std::int32_t>(model.nodes.size()))
		{
			loadedNode.children.push_back(load_node(model, childIndex));
		}
	}

	return loadedNode;
}

} // anonymous namespace

LoadedGltfModel load_model(const CesiumGltf::Model& model)
{
	std::vector<LoadedGltfNode> loadedRootNodes;

	if (model.scenes.empty())
	{
		return {};
	}

	// Default scene index (falling back to the first if not set).
	const std::int32_t sceneIndex =
		(model.scene >= 0 &&
			model.scene < static_cast<std::int32_t>(model.scenes.size()))
		? model.scene
		: 0;

	for (const std::int32_t rootIndex : model.scenes[sceneIndex].nodes)
	{
		if (rootIndex >= 0 &&
			rootIndex < static_cast<std::int32_t>(model.nodes.size()))
		{
			loadedRootNodes.push_back(load_node(model, rootIndex));
		}
	}

	return LoadedGltfModel{.rootNodes = std::move(loadedRootNodes)};
}

std::optional<LoadedGltfModel> read_model(std::span<const std::byte> bytes)
{
	const CesiumGltfReader::GltfReader reader;

	CesiumGltfReader::GltfReaderResult result = reader.readGltf(bytes);
	for (const std::string& warning : result.warnings)
	{
		OP_LOG_WARN("glTF: {}", warning);
	}
	for (const std::string& error : result.errors)
	{
		OP_LOG_ERROR("glTF: {}", error);
	}
	if (!result.model)
	{
		return std::nullopt;
	}

	return load_model(*result.model);
}

} // namespace gltf
