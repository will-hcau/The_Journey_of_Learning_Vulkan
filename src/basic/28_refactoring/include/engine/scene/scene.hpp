#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

struct ModelHandle
{
    uint32_t index;
};

struct SceneObject
{
    ModelHandle model;
    glm::mat4 transform{1.0F};
};

class Scene
{
public:
    void add(ModelHandle model, const glm::mat4& transform = glm::mat4(1.0F))
    {
        _objects.push_back({model, transform});
    }

    const std::vector<SceneObject>& objects() const { return _objects; }

private:
    std::vector<SceneObject> _objects;
};
