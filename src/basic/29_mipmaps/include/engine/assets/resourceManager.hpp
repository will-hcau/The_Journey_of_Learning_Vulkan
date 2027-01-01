#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include "commandBuffer.hpp"
#include "descriptorSets.hpp"
#include "frameResources.hpp"
#include "scene.hpp"
#include "textureImage.hpp"

struct SceneBounds
{
    glm::vec3 center;
    float radius;
};

class GpuModel
{
public:
    GpuModel(const Device&, const ModelData&, vk::DescriptorSetLayout,
             const std::vector<std::unique_ptr<FrameResources>>&);

    const SceneBounds& bounds() const { return _bounds; }

    void appendDraws(std::vector<DrawCommand>&, const glm::mat4& transform) const;

private:
    SceneBounds _bounds;
    VertexBuffer _vertices;
    IndexBuffer _indices;
    std::vector<std::unique_ptr<TextureImage>> _textures;
    DescriptorSets _descriptors;
    std::vector<MeshInstance> _instances;
};

class ResourceManager
{
public:
    ResourceManager(const Device&, vk::DescriptorSetLayout,
                    const std::vector<std::unique_ptr<FrameResources>>&);

    ModelHandle loadModel(const std::filesystem::path&);
    const GpuModel& model(ModelHandle) const;

private:
    const Device& _device;
    vk::DescriptorSetLayout _layout;
    const std::vector<std::unique_ptr<FrameResources>>& _frames;

    std::vector<std::unique_ptr<GpuModel>> _models;
};
