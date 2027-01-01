#pragma once

#include "modelLoader.hpp"

class ModelLoaderObj final : public ModelLoader
{
protected:
    ModelData read(const std::filesystem::path& path) const override;
};
