#pragma once

#include <filesystem>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/AABB.hpp"

namespace core
{
    struct GltfImage
    {
        int width;
        int height;

        int channels;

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

        // Not using our AABB class for bbox, to keep
        // the reader dumb and reusable
        glm::vec3 bboxMin;
        glm::vec3 bboxMax;
    };

    struct GltfMesh
    {
        std::vector<GltfPrimitive> primitives;

        glm::vec3 bboxMin;
        glm::vec3 bboxMax;
    };

    struct GltfNode
    {
        std::vector<int> children;

        int meshIndex = -1;

        glm::vec3 translation{ 0.0f };
        glm::quat rotation{ 1, 0, 0, 0 };
        glm::vec3 scale{ 1.0f };
        
        std::optional<glm::mat4> matrix; // if present, overrides trs above
    };

    struct GltfScene
    {
        std::vector<int> rootNodes;
    };

    struct GltfAsset
    {
        std::vector<GltfScene> scenes;
        int defaultScene = 0;

        std::vector<GltfNode> nodes;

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