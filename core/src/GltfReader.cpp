#include "core/GltfReader.hpp"

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>

namespace core
{
    // Get raw pointer to accessor data
    static const unsigned char* accessor_data(const tinygltf::Model& model,
        const tinygltf::Accessor& accessor)
    {
        const tinygltf::BufferView& view = model.bufferViews.at(accessor.bufferView);

        const tinygltf::Buffer& buffer = model.buffers.at(view.buffer);

        return buffer.data.data() + view.byteOffset + accessor.byteOffset;
    }

    static void init_gltf_bounds(glm::vec3& min, glm::vec3& max)
    {
        min = glm::vec3(std::numeric_limits<float>::max());
        max = glm::vec3(std::numeric_limits<float>::lowest());
    }

    static void expand_gltf_bounds(glm::vec3& min, glm::vec3& max,
        const glm::vec3& position)
    {
        min = glm::min(min, position);
        max = glm::max(max, position);
    }

    GltfAsset GltfReader::read(const std::filesystem::path& path)
    {
        tinygltf::TinyGLTF loader;
        tinygltf::Model model;
        std::string error;
        std::string warning;

        bool success = false;
        if (path.extension() == ".glb")
        {
            success = loader.LoadBinaryFromFile(&model, &error, &warning,
                path.string());
        }
        else
        {
            success = loader.LoadASCIIFromFile(&model, &error, &warning,
                path.string());
        }

        if (!warning.empty())
        {
            std::fprintf(stderr, "glTF warning: %s\n", warning.c_str());
        }

        if (!success)
        {
            throw std::runtime_error("Failed to load glTF: " + error);
        }

        GltfAsset asset;

        // Images
        asset.images.reserve(model.images.size());
        for (const tinygltf::Image& image : model.images)
        {
            GltfImage outImage;
            outImage.width = image.width;
            outImage.height = image.height;
            outImage.channels = image.component;
            outImage.pixels = image.image; // already decoded by stb

            asset.images.push_back(std::move(outImage));
        }

        // Samplers
        asset.samplers.reserve(model.samplers.size());
        for (const tinygltf::Sampler& sampler : model.samplers)
        {
            asset.samplers.push_back(GltfSampler{
                sampler.minFilter,
                sampler.magFilter,
                sampler.wrapS,
                sampler.wrapT
                });
        }

        // Textures
        asset.textures.reserve(model.textures.size());
        for (const tinygltf::Texture& texture : model.textures)
        {
            asset.textures.push_back(GltfTexture{
                texture.source,
                texture.sampler
                });
        }

        // Materials (PBR metallic-roughness)
        asset.materials.reserve(model.materials.size());
        for (const tinygltf::Material& m : model.materials)
        {
            GltfMaterial material;

            const auto& pbr = m.pbrMetallicRoughness;

            material.baseColorFactor = glm::vec4(
                pbr.baseColorFactor[0],
                pbr.baseColorFactor[1],
                pbr.baseColorFactor[2],
                pbr.baseColorFactor[3]);

            material.baseColorTexture = pbr.baseColorTexture.index;

            material.normalTexture = m.normalTexture.index;

            material.metallicRoughnessTexture = pbr.metallicRoughnessTexture.index;

            material.metallic = float(pbr.metallicFactor);
            material.roughness = float(pbr.roughnessFactor);

            asset.materials.push_back(material);
        }

        // Meshes & primitives
        asset.meshes.reserve(model.meshes.size());
        for (const tinygltf::Mesh& mesh : model.meshes)
        {
            GltfMesh outMesh;
            init_gltf_bounds(outMesh.bboxMin, outMesh.bboxMax);

            for (const tinygltf::Primitive& primitive : mesh.primitives)
            {
                GltfPrimitive outPrimitive;
                init_gltf_bounds(outPrimitive.bboxMin, outPrimitive.bboxMax);

                // Position (required)
                auto posIt = primitive.attributes.find("POSITION");
                if (posIt == primitive.attributes.end())
                {
                    throw std::runtime_error("glTF primitive missing POSITION");
                }

                const tinygltf::Accessor& posAcc = model.accessors.at(posIt->second);

                // Reinterpret cast does not alter memory,
                // only the type it interprets this memory as
                const float* posData = reinterpret_cast<const float*>(
                        accessor_data(model, posAcc)
                    );

                outPrimitive.positions.resize(posAcc.count);
                std::memcpy(outPrimitive.positions.data(), posData,
                    posAcc.count * sizeof(glm::vec3));

                // Bounds from accessor if available
                if (posAcc.minValues.size() == 3 &&
                    posAcc.maxValues.size() == 3)
                {
                    outPrimitive.bboxMin = glm::vec3(
                        float(posAcc.minValues[0]),
                        float(posAcc.minValues[1]),
                        float(posAcc.minValues[2]));

                    outPrimitive.bboxMax = glm::vec3(
                        float(posAcc.maxValues[0]),
                        float(posAcc.maxValues[1]),
                        float(posAcc.maxValues[2]));
                }
                else
                {
                    for (const glm::vec3& position : outPrimitive.positions)
                    {
                        expand_gltf_bounds(outPrimitive.bboxMin, outPrimitive.bboxMax, position);
                    }
                }
                // TODO: delete, this is a hack to normalize models for testing
                glm::vec3 extent = outPrimitive.bboxMax - outPrimitive.bboxMin;
                glm::vec3 center = (outPrimitive.bboxMin + outPrimitive.bboxMax) * 0.5f;

                for (glm::vec3& position : outPrimitive.positions)
                {

                    position.x = (position.x - center.x) / extent.x;
                    position.y = (position.y - center.y) / extent.y;
                    position.z = (position.z - center.z) / extent.z;
                }

                // Normal (optional)
                if (auto it = primitive.attributes.find("NORMAL");
                    it != primitive.attributes.end())
                {
                    const auto& acc = model.accessors.at(it->second);
                    const float* data =
                        reinterpret_cast<const float*>(
                            accessor_data(model, acc));

                    outPrimitive.normals.resize(acc.count);
                    std::memcpy(outPrimitive.normals.data(), data,
                        acc.count * sizeof(glm::vec3));
                }

                // Uv (optional)
                if (auto it = primitive.attributes.find("TEXCOORD_0");
                    it != primitive.attributes.end())
                {
                    const auto& acc = model.accessors.at(it->second);
                    const float* data =
                        reinterpret_cast<const float*>(
                            accessor_data(model, acc));

                    outPrimitive.uvs.resize(acc.count);
                    std::memcpy(outPrimitive.uvs.data(), data,
                        acc.count * sizeof(glm::vec2));
                }

                // Indices (optional)
                if (primitive.indices >= 0)
                {
                    const auto& acc = model.accessors.at(primitive.indices);

                    const unsigned char* data = accessor_data(model, acc);

                    outPrimitive.indices.resize(acc.count);

                    if (acc.componentType ==
                        TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
                    {
                        const uint16_t* src = reinterpret_cast<const uint16_t*>(data);
                        for (size_t i = 0; i < acc.count; ++i)
                        {
                            outPrimitive.indices[i] = src[i];
                        }
                    }
                    else if (acc.componentType ==
                        TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT)
                    {
                        std::memcpy(outPrimitive.indices.data(), data,
                            acc.count * sizeof(uint32_t));
                    }
                    else
                    {
                        throw std::runtime_error("Unsupported glTF index type");
                    }
                }

                outPrimitive.materialIndex = primitive.material;
                outMesh.primitives.push_back(std::move(outPrimitive));
            }

            // Expand mesh bounds from primitives
            for (const auto& p : outMesh.primitives)
            {
                expand_gltf_bounds(outMesh.bboxMin, outMesh.bboxMax, p.bboxMin);
                expand_gltf_bounds(outMesh.bboxMin, outMesh.bboxMax, p.bboxMax);
            }

            asset.meshes.push_back(std::move(outMesh));
        }

        // Nodes
        asset.nodes.reserve(model.nodes.size());
        for (const tinygltf::Node& node : model.nodes)
        {
            GltfNode outNode;
            outNode.children = node.children;
            outNode.meshIndex = node.mesh;

            if (!node.translation.empty())
            {
                outNode.translation = glm::vec3(float(node.translation[0]),
                    float(node.translation[1]), float(node.translation[2]));
            }

            if (!node.rotation.empty())
            {
                outNode.rotation = glm::quat(float(node.rotation[3]),
                    float(node.rotation[0]), float(node.rotation[1]),
                    float(node.rotation[2]));
            }

            if (!node.scale.empty())
            {
                outNode.scale = glm::vec3(float(node.scale[0]),
                    float(node.scale[1]), float(node.scale[2]));
            }

            if (!node.matrix.empty())
            {
                glm::mat4 m(1.0f);
                for (int i = 0; i < 16; ++i)
                {
                    m[i / 4][i % 4] = float(node.matrix[i]);
                }
                outNode.matrix = m;
            }

            asset.nodes.push_back(std::move(outNode));
        }

        // Scenes
        asset.scenes.reserve(model.scenes.size());
        for (const tinygltf::Scene& scene : model.scenes)
        {
            asset.scenes.push_back({ scene.nodes });
        }

        asset.defaultScene = model.defaultScene;

        return asset;
    }

}