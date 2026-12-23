#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "modelVertex.hpp"

/** CPU-side mesh data ready for upload to the vertex and index buffers. */
struct ModelData
{
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
};

/** Loads a textured, single-material OBJ into the sample's vertex format. */
class ModelLoader
{
public:
    static ModelData load(const std::filesystem::path& path);
};
