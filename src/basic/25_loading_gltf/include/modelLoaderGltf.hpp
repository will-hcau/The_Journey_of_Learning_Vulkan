#pragma once

#include "modelLoader.hpp"

class ModelLoaderGltf final : public ModelLoader
{
protected:
    ModelData read(const std::filesystem::path& path) const override;
};
