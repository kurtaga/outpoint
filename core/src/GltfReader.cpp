#include "core/GltfReader.hpp"

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>

namespace core
{
    static const unsigned char* getBufferData(const tinygltf::Model& model,
        const tinygltf::Accessor& accessor)
    {
        const auto& bufferView = model.bufferViews[accessor.bufferView];
        const auto& buffer = model.buffers[bufferView.buffer];

        return buffer.data.data() + bufferView.byteOffset + accessor.byteOffset;
    }

    GltfAsset GltfReader::read(const std::filesystem::path& path)
    {
        tinygltf::TinyGLTF loader;
        tinygltf::Model model;
        std::string err, warn;

        bool ok = false;
        if (path.extension() == ".glb")
            ok = loader.LoadBinaryFromFile(&model, &err, &warn, path.string());
        else
            ok = loader.LoadASCIIFromFile(&model, &err, &warn, path.string());

        if (!warn.empty())
            std::fprintf(stderr, "glTF warning: %s\n", warn.c_str());

        if (!ok)
            throw std::runtime_error("Failed to load glTF: " + err);

        GltfAsset asset;

        // images
        asset.images.reserve(model.images.size());
        for (const auto& img : model.images)
        {
            GltfImage out{};
            out.width = img.width;
            out.height = img.height;
            out.components = img.component;
            out.pixels = img.image; // already RGBA8 if loaded via stb
            asset.images.push_back(std::move(out));
        }

        // samplers
        asset.samplers.reserve(model.samplers.size());
        for (const auto& s : model.samplers)
        {
            asset.samplers.push_back({
                s.minFilter,
                s.magFilter,
                s.wrapS,
                s.wrapT
                });
        }

        // textures
        asset.textures.reserve(model.textures.size());
        for (const auto& t : model.textures)
        {
            asset.textures.push_back({
                t.source,
                t.sampler
                });
        }


        // materials
        asset.materials.reserve(model.materials.size());
        for (const auto& m : model.materials)
        {
            GltfMaterial mat;

            const auto& pbr = m.pbrMetallicRoughness;

            mat.baseColorFactor = glm::vec4(
                pbr.baseColorFactor[0],
                pbr.baseColorFactor[1],
                pbr.baseColorFactor[2],
                pbr.baseColorFactor[3]);

            mat.baseColorTexture =
                pbr.baseColorTexture.index >= 0
                ? pbr.baseColorTexture.index
                : -1;

            mat.metallic = static_cast<float>(pbr.metallicFactor);
            mat.roughness = static_cast<float>(pbr.roughnessFactor);

            mat.normalTexture =
                m.normalTexture.index >= 0
                ? m.normalTexture.index
                : -1;

            mat.metallicRoughnessTexture =
                pbr.metallicRoughnessTexture.index >= 0
                ? pbr.metallicRoughnessTexture.index
                : -1;

            asset.materials.push_back(mat);
        }

        // meshes
        asset.meshes.reserve(model.meshes.size());

        for (const auto& mesh : model.meshes)
        {
            GltfMesh outMesh;

            for (const auto& prim : mesh.primitives)
            {
                GltfPrimitive outPrim;

                auto posIt = prim.attributes.find("POSITION");
                if (posIt == prim.attributes.end())
                    throw std::runtime_error("Primitive missing POSITION");

                const auto& posAcc = model.accessors[posIt->second];
                const float* posData =
                    reinterpret_cast<const float*>(getBufferData(model, posAcc));

                outPrim.positions.resize(posAcc.count);
                std::memcpy(outPrim.positions.data(),
                    posData,
                    posAcc.count * sizeof(glm::vec3));

                if (auto it = prim.attributes.find("NORMAL");
                    it != prim.attributes.end())
                {
                    const auto& acc = model.accessors[it->second];
                    const float* data =
                        reinterpret_cast<const float*>(getBufferData(model, acc));

                    outPrim.normals.resize(acc.count);
                    std::memcpy(outPrim.normals.data(),
                        data,
                        acc.count * sizeof(glm::vec3));
                }

                if (auto it = prim.attributes.find("TEXCOORD_0");
                    it != prim.attributes.end())
                {
                    const auto& acc = model.accessors[it->second];
                    const float* data =
                        reinterpret_cast<const float*>(getBufferData(model, acc));

                    outPrim.uvs.resize(acc.count);
                    std::memcpy(outPrim.uvs.data(),
                        data,
                        acc.count * sizeof(glm::vec2));
                }

                if (prim.indices >= 0)
                {
                    const auto& acc = model.accessors[prim.indices];
                    const unsigned char* data = getBufferData(model, acc);

                    outPrim.indices.resize(acc.count);

                    if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
                    {
                        const uint16_t* src =
                            reinterpret_cast<const uint16_t*>(data);
                        for (size_t i = 0; i < acc.count; ++i)
                            outPrim.indices[i] = src[i];
                    }
                    else if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT)
                    {
                        std::memcpy(outPrim.indices.data(),
                            data,
                            acc.count * sizeof(uint32_t));
                    }
                    else
                    {
                        throw std::runtime_error("Unsupported index type");
                    }
                }

                outPrim.materialIndex = prim.material;
                outMesh.primitives.push_back(std::move(outPrim));
            }

            asset.meshes.push_back(std::move(outMesh));
        }

        return asset;
    }

}