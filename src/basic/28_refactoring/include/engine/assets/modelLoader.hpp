#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

#include "model.hpp"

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
