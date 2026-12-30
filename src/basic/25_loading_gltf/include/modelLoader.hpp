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

/** CPU data for one textured mesh. */
struct ModelData
{
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    ModelTexture texture;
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
