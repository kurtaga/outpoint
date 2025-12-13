#pragma once

#include <filesystem>
#include <vector>

#include <tiny_gltf.h>
#include <glm/glm.hpp>

namespace core
{
	struct GltfMesh
	{
		std::vector<glm::vec3> positions;
		std::vector<glm::vec3> normals;
		std::vector<glm::vec3> colors;

		glm::mat4 modelMatrix;
	};

	class GltfReader
	{
	public:
		static GltfMesh read(const std::filesystem::path& path)
		{

		}
	};
}