#include "resourceManager.hpp"
#include "logger.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace
{
SceneBounds calculateBounds(const ModelData& model)
{
    if (model.instances.empty() || model.indices.empty())
        throw std::runtime_error("model has no drawable geometry");

    // Bounds include imported node transforms so the demo can frame the whole scene.
    glm::vec3 minimum(std::numeric_limits<float>::max());
    glm::vec3 maximum(std::numeric_limits<float>::lowest());
    for (const auto& instance : model.instances)
    {
        for (uint32_t i = 0; i < instance.indexCount; ++i)
        {
            const auto index = model.indices.at(instance.firstIndex + i);
            const auto& vertex = model.vertices.at(index);
            const glm::vec3 position(instance.worldTransform * glm::vec4(vertex.position, 1.0F));
            minimum = glm::min(minimum, position);
            maximum = glm::max(maximum, position);
        }
    }
    return {(minimum + maximum) * 0.5F, std::max(glm::length(maximum - minimum) * 0.5F, 0.01F)};
}
}

GpuModel::GpuModel(const Device& device, const ModelData& model, vk::DescriptorSetLayout layout,
                   const std::vector<std::unique_ptr<FrameResources>>& frames)
    : _bounds(calculateBounds(model)),
      _vertices(device, model.vertices.data(), model.vertices.size() * sizeof(ModelVertex)),
      _indices(device, model.indices.data(), model.indices.size()),
      _descriptors(device, layout, static_cast<uint32_t>(frames.size()), static_cast<uint32_t>(model.materials.size())),
      _instances(model.instances)
{
    for (const auto& material : model.materials)
        _textures.push_back(std::make_unique<TextureImage>(device, material.rgba.data(), material.width, material.height));

    // Each material needs a descriptor for each frame's uniform buffer. Textures
    // are shared across those frames.
    Logger::log(LogLevel::Verbose, "Creating ", _textures.size(), " textures and ", frames.size(), " frame descriptors per material");
    for (uint32_t frame = 0; frame < frames.size(); ++frame)
    {
        for (uint32_t material = 0; material < _textures.size(); ++material)
        {
            _descriptors.writeUniformBuffer(frame, material, frames[frame]->uniforms());
            _descriptors.writeTexture(frame, material, *_textures[material]);
        }
    }
}

void GpuModel::appendDraws(std::vector<DrawCommand>& draws, const glm::mat4& transform) const
{
    // Apply the scene object transform outside the imported node transform.
    for (const auto& instance : _instances)
        draws.push_back({&_vertices, &_indices, &_descriptors, transform * instance.worldTransform,
                         instance.firstIndex, instance.indexCount, instance.materialIndex});
}

ResourceManager::ResourceManager(const Device& device, vk::DescriptorSetLayout layout,
                                 const std::vector<std::unique_ptr<FrameResources>>& frames)
    : _device(device), _layout(layout), _frames(frames)
{
}

ModelHandle ResourceManager::loadModel(const std::filesystem::path& path)
{
    Logger::log(LogLevel::Info, "[Assets] Loading model ", path.string());
    const auto data = ModelLoader(path).load();
    const ModelHandle handle{static_cast<uint32_t>(_models.size())};
    _models.push_back(std::make_unique<GpuModel>(_device, data, _layout, _frames));
    Logger::log(LogLevel::Debug, "[Assets] Uploaded model ", handle.index, " with ", data.vertices.size(), " vertices");
    return handle;
}

const GpuModel& ResourceManager::model(ModelHandle handle) const
{
    return *_models.at(handle.index);
}
