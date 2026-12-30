#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

#include "modelVertex.hpp"

struct ModelTexture
{
    uint32_t width = 1;
    uint32_t height = 1;
    std::vector<uint8_t> rgba{255, 255, 255, 255};
};

/** One textured mesh and the transforms of its scene instances. */
struct MeshInstance
{
    glm::mat4 worldTransform{1.0F};
};

struct ModelData
{
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    ModelTexture texture;
    std::vector<MeshInstance> instances;
};

/** Selects a reader by file extension. Readers return the same vertex format. */
class ModelLoader
{
public:
    explicit ModelLoader(const std::filesystem::path& path);
    virtual ~ModelLoader() = default;

    ModelData load() const;

protected:
    ModelLoader() = default;
    virtual ModelData read(const std::filesystem::path& path) const;

private:
    std::filesystem::path _path;
    std::unique_ptr<ModelLoader> _reader;
};
