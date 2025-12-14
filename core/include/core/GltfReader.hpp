#pragma once

#include <filesystem>
#include <vector>

#include <glm/glm.hpp>

namespace core
{
    struct GltfImage
    {
        int width;
        int height;
        int components;
        std::vector<uint8_t> pixels;
    };

    struct GltfSampler
    {
        int minFilter; // nereast, linear
        int magFilter;
        int wrapS;
        int wrapT;
    };

    struct GltfMaterial
    {
        int baseColorTexture = -1;
        glm::vec4 baseColorFactor{ 1 };

        int normalTexture = -1;
        int metallicRoughnessTexture = -1;

        float metallic = 1.0f;
        float roughness = 1.0f;
    };

    struct GltfTexture
    {
        int imageIndex;
        int samplerIndex;
    };

    struct GltfPrimitive
    {
        std::vector<glm::vec3> positions;
        std::vector<glm::vec3> normals;
        std::vector<glm::vec2> uvs;
        std::vector<glm::vec4> colors;
        std::vector<uint32_t> indices;
        int materialIndex = -1;
    };

    struct GltfMesh
    {
        std::vector<GltfPrimitive> primitives;
    };

    struct GltfAsset
    {
        std::vector<GltfMesh> meshes;
        std::vector<GltfImage> images;
        std::vector<GltfSampler> samplers;
        std::vector<GltfTexture> textures;
        std::vector<GltfMaterial> materials;
    };

	class GltfReader
	{
	public:
        static GltfAsset read(const std::filesystem::path& path);
	};
}