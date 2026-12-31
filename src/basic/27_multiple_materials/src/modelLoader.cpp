#include "modelLoader.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

#include "modelLoaderGltf.hpp"
#include "modelLoaderObj.hpp"

ModelLoader::ModelLoader(const std::filesystem::path& path) : _path(path)
{
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (extension == ".obj")
        _reader = std::make_unique<ModelLoaderObj>();
    else if (extension == ".gltf" || extension == ".glb")
        _reader = std::make_unique<ModelLoaderGltf>();
    else
        throw std::invalid_argument("unsupported model extension: " + extension);
}

ModelData ModelLoader::load() const
{
    auto model = read(_path);
    // OBJ has no scene hierarchy in this sample.
    if (model.instances.empty())
        model.instances.push_back({.indexCount = static_cast<uint32_t>(model.indices.size())});
    return model;
}

ModelData ModelLoader::read(const std::filesystem::path& path) const
{
    if (!_reader)
        throw std::logic_error("model reader was not selected");
    return _reader->read(path);
}
