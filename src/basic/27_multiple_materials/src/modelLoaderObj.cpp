#include "modelLoaderObj.hpp"

#include <functional>
#include <memory>

#include <stb_image.h>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <tiny_obj_loader.h>

#include "log.h"

namespace
{
// OBJ corners reference positions and UVs separately. A position can have
// different UVs along a seam, so both indices identify a renderable vertex.
struct VertexKey
{
    int position;
    int texCoord;

    bool operator==(const VertexKey&) const = default;
};

struct VertexKeyHash
{
    std::size_t operator()(const VertexKey& key) const noexcept
    {
        const auto position = std::hash<int>{}(key.position);
        const auto texCoord = std::hash<int>{}(key.texCoord);
        return position ^ (texCoord + 0x9e3779b9U + (position << 6) + (position >> 2));
    }
};
}

ModelData ModelLoaderObj::read(const std::filesystem::path& path) const
{
    tinyobj::attrib_t attributes;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warning, error;

    // Resolve the companion MTL relative to the OBJ, regardless of the working directory.
    const auto materialDirectory = path.parent_path().string() + "/";

    if (!tinyobj::LoadObj(&attributes, &shapes, &materials, &warning, &error,
                          path.string().c_str(), materialDirectory.c_str(), true))
        throw std::runtime_error("failed to load OBJ: " + path.string() + ": " + warning + error);

    if (!warning.empty())
        LOG_INFO("OBJ loader: " << warning);

    ModelData model;
    std::unordered_map<VertexKey, uint32_t, VertexKeyHash> uniqueVertices;
    int materialId = -1;

    for (const auto& shape : shapes)
    {
        // This sample binds one texture for the whole mesh.
        for (const int id : shape.mesh.material_ids)
        {
            if (id < 0)
                throw std::runtime_error("OBJ face has no material");

            if (materialId != -1 && materialId != id)
                throw std::runtime_error("this sample requires a single OBJ material");

            materialId = id;
        }

        // tinyobjloader triangulates faces. Each corner becomes an index into
        // our interleaved vertex buffer, reusing vertices with identical UVs.
        for (const auto& corner : shape.mesh.indices)
        {
            const VertexKey key{corner.vertex_index, corner.texcoord_index};
            if (key.position < 0 || key.texCoord < 0 ||
                static_cast<std::size_t>(key.position) >= attributes.vertices.size() / 3 ||
                static_cast<std::size_t>(key.texCoord) >= attributes.texcoords.size() / 2)
                throw std::runtime_error("OBJ contains a missing or invalid position or UV");

            // Insert a new vertex only when this position/UV pair is first seen.
            auto [entry, inserted] = uniqueVertices.try_emplace(key, 0);

            if (inserted)
            {
                if (model.vertices.size() >= std::numeric_limits<uint32_t>::max())
                    throw std::runtime_error("OBJ has too many vertices");

                const auto p = static_cast<std::size_t>(key.position) * 3;
                const auto t = static_cast<std::size_t>(key.texCoord) * 2;

                entry->second = static_cast<uint32_t>(model.vertices.size());

                model.vertices.push_back(ModelVertex{
                    // The tutorial's OBJ asset already uses Z as up.
                    .position = {attributes.vertices[p], attributes.vertices[p + 1], attributes.vertices[p + 2]},
                    .color = {1.0F, 1.0F, 1.0F},
                    // OBJ's V origin is at the bottom of the image.
                    .texCoord = {attributes.texcoords[t], 1.0F - attributes.texcoords[t + 1]}});
            }

            model.indices.push_back(entry->second);
        }
    }
    if (model.indices.empty() || model.indices.size() > std::numeric_limits<uint32_t>::max())
        throw std::runtime_error("OBJ has no drawable indices or exceeds the draw limit");

    const auto& material = materials.at(static_cast<std::size_t>(materialId));
    if (material.diffuse_texname.empty())
        throw std::runtime_error("OBJ material has no diffuse texture");
    const auto texturePath = path.parent_path() / material.diffuse_texname;
    int width = 0, height = 0, channels = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(texturePath.string().c_str(), &width, &height, &channels, STBI_rgb_alpha), &stbi_image_free);
    if (!pixels || width <= 0 || height <= 0)
        throw std::runtime_error("failed to load OBJ texture: " + texturePath.string());
    model.materials[0].width = static_cast<uint32_t>(width);
    model.materials[0].height = static_cast<uint32_t>(height);
    model.materials[0].rgba.assign(pixels.get(), pixels.get() + static_cast<std::size_t>(width) * height * 4);

    LOG_INFO("Loaded model with " << model.vertices.size() << " vertices and " << model.indices.size() << " indices.");
    return model;
}
