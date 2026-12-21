#pragma once

#include <array>
#include <cstddef>

#include <glm/glm.hpp>
#include <vulkan/vulkan_raii.hpp>

/** The vertex shape shared by main.cpp and the pipeline helper. */
struct TriangleVertex
{
    glm::vec2 position;
    glm::vec3 color;
    glm::vec2 texCoord;

    static vk::VertexInputBindingDescription bindingDescription()
    {
        return {.binding = 0, .stride = sizeof(TriangleVertex), .inputRate = vk::VertexInputRate::eVertex};
    }

    // Keep color in the vertex data at its usual place, but only expose position and UV to this shader.
    static std::array<vk::VertexInputAttributeDescription, 2> attributeDescriptions()
    {
        return {{
            {.location = 0, .binding = 0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(TriangleVertex, position)},
            {.location = 2, .binding = 0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(TriangleVertex, texCoord)}}};
    }
};
