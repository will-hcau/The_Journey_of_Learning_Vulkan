#include "modelLoaderGltf.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <functional>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <limits>
#include <stdexcept>
#include <string>

#include <tiny_gltf.h>

#include "log.h"

namespace
{
// Accessors describe a typed view into a buffer. Respect both offsets and
// the optional stride, which also allows interleaved vertex attributes.
class AccessorView
{
public:
    AccessorView(const tinygltf::Model& model, int index)
    {
        if (index < 0 || static_cast<std::size_t>(index) >= model.accessors.size())
            throw std::runtime_error("invalid glTF accessor index");
        const auto& accessor = model.accessors[index];
        if (accessor.sparse.isSparse || accessor.bufferView < 0)
            throw std::runtime_error("sparse glTF accessors are not supported in this sample");

        const auto& view = model.bufferViews.at(accessor.bufferView);
        const auto& buffer = model.buffers.at(view.buffer).data;
        const int stride = accessor.ByteStride(view);
        const int componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
        const int components = tinygltf::GetNumComponentsInType(accessor.type);
        if (stride <= 0 || componentSize <= 0 || components <= 0)
            throw std::runtime_error("invalid glTF accessor layout");

        // A VEC3 of floats takes 3 * 4 = 12 bytes. The stride is the
        // distance to the next element and can include other attributes.
        const auto elementSize = static_cast<std::size_t>(componentSize) * components;
        _stride = static_cast<std::size_t>(stride);
        // Check both the buffer view and the accessor's last element before
        // keeping a pointer into the buffer.
        if (view.byteOffset > buffer.size() || view.byteLength > buffer.size() - view.byteOffset ||
            accessor.byteOffset > view.byteLength || _stride < elementSize)
            throw std::runtime_error("glTF accessor exceeds its buffer view");
        const auto available = view.byteLength - accessor.byteOffset;
        if (accessor.count && (available < elementSize || (accessor.count - 1) > (available - elementSize) / _stride))
            throw std::runtime_error("glTF accessor exceeds its buffer view");

        // Offsets are measured from the buffer and then from the buffer view.
        _data = buffer.data() + view.byteOffset + accessor.byteOffset;
        _accessor = &accessor;
    }

    const tinygltf::Accessor& description() const { return *_accessor; }

    template <typename T>
    T component(std::size_t element, std::size_t componentIndex = 0) const
    {
        // Move to the element using its stride, then to the requested
        // component. memcpy also works when the address is not aligned for T.
        T value;
        std::memcpy(&value, _data + element * _stride + componentIndex * sizeof(T), sizeof(T));
        return value;
    }

private:
    const unsigned char* _data = nullptr;
    const tinygltf::Accessor* _accessor = nullptr;
    std::size_t _stride = 0;
};

void requireFloatAttribute(const AccessorView& view, int type)
{
    const auto& accessor = view.description();
    if (accessor.type != type || accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT)
        throw std::runtime_error("this sample requires floating point glTF vertex attributes");
}

glm::mat4 localTransform(const tinygltf::Node& node)
{
    // glTF can store a complete matrix or separate translation, rotation
    // and scale values. A missing transform component uses its identity value.
    if (!node.matrix.empty())
    {
        if (node.matrix.size() != 16)
            throw std::runtime_error("invalid glTF node matrix");
        glm::mat4 matrix(1.0F);
        // glTF and GLM both store matrices in column major order.
        for (std::size_t column = 0; column < 4; ++column)
            for (std::size_t row = 0; row < 4; ++row)
                matrix[column][row] = static_cast<float>(node.matrix[column * 4 + row]);
        return matrix;
    }

    if ((!node.translation.empty() && node.translation.size() != 3) ||
        (!node.rotation.empty() && node.rotation.size() != 4) ||
        (!node.scale.empty() && node.scale.size() != 3))
        throw std::runtime_error("invalid glTF node transform");

    glm::vec3 translation(0.0F), scale(1.0F);
    glm::quat rotation = glm::identity<glm::quat>();
    if (!node.translation.empty())
        translation = glm::vec3(node.translation[0], node.translation[1], node.translation[2]);
    if (!node.scale.empty())
        scale = glm::vec3(node.scale[0], node.scale[1], node.scale[2]);
    if (!node.rotation.empty())
        // glTF stores XYZW. The GLM quaternion constructor takes WXYZ.
        rotation = glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]);

    // With column vectors, the rightmost operation happens first.
    // Apply scale, then rotation, then translation.
    return glm::translate(glm::mat4(1.0F), translation) * glm::mat4_cast(rotation) * glm::scale(glm::mat4(1.0F), scale);
}

std::vector<MeshInstance> sceneInstances(const tinygltf::Model& model)
{
    // Start with the selected scene's root nodes. If the file has no
    // default scene, this sample uses the first one.
    if (model.scenes.empty())
        throw std::runtime_error("glTF has no scene");
    const int sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
    const auto& scene = model.scenes.at(sceneIndex);
    std::vector<MeshInstance> instances;
    // Track the current recursion path so a cycle cannot recurse forever.
    std::vector<bool> visiting(model.nodes.size(), false);

    // Each visit receives the world matrix of its parent. Nodes can contain
    // a mesh, children, or both.
    const std::function<void(int, const glm::mat4&)> visit = [&](int index, const glm::mat4& parent)
    {
        if (index < 0 || static_cast<std::size_t>(index) >= model.nodes.size())
            throw std::runtime_error("invalid glTF node index");
        if (visiting[index])
            throw std::runtime_error("cycle in glTF node hierarchy");
        visiting[index] = true;
        const auto& node = model.nodes[index];
        // Combine the inherited transform with this node's local transform.
        const glm::mat4 world = parent * localTransform(node);
        if (node.mesh >= 0)
        {
            if (node.mesh != 0)
                throw std::runtime_error("this sample requires a single glTF mesh");
            // Save the matrix for the draw command. The shader applies it
            // to each vertex of the shared mesh.
            instances.push_back({world});
        }
        // Children inherit this node's world matrix as their parent matrix.
        for (const int child : node.children)
            visit(child, world);
        visiting[index] = false;
    };

    // glTF uses Y up. Rotate the scene 90 degrees around X to match
    // the renderer's Z-up convention. Apply this once at each root.
    const glm::mat4 toZUp = glm::rotate(
        glm::mat4(1.0F), glm::radians(90.0F), glm::vec3(1.0F, 0.0F, 0.0F));
    for (const int root : scene.nodes)
        visit(root, toZUp);
    if (instances.empty())
        throw std::runtime_error("glTF scene has no mesh instances");
    return instances;
}

ModelTexture readBaseColor(const tinygltf::Model& model, const tinygltf::Material& material)
{
    const auto& info = material.pbrMetallicRoughness.baseColorTexture;
    if (info.index < 0)
        return {}; // White texture lets the base color factor show through.
    if (info.texCoord != 0)
        throw std::runtime_error("this sample requires TEXCOORD_0 for base color");

    // The material points to a texture, which in turn points to the image
    // that tinygltf has already decoded.
    const auto& texture = model.textures.at(info.index);
    const auto& image = model.images.at(texture.source);
    if (image.width <= 0 || image.height <= 0 || image.bits != 8 ||
        image.pixel_type != TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE || image.component < 1 || image.component > 4)
        throw std::runtime_error("this sample requires an 8-bit glTF base color image");

    const auto count = static_cast<std::size_t>(image.width) * image.height;
    if (count > std::numeric_limits<std::size_t>::max() / 4 ||
        image.image.size() / static_cast<std::size_t>(image.component) < count)
        throw std::runtime_error("invalid glTF image size");

    ModelTexture result;
    result.width = static_cast<uint32_t>(image.width);
    result.height = static_cast<uint32_t>(image.height);
    result.rgba.resize(count * 4);
    // Convert each pixel to four channels for the Vulkan texture upload.
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto* src = image.image.data() + i * image.component;
        auto* dst = result.rgba.data() + i * 4;
        dst[0] = src[0];
        dst[1] = image.component >= 3 ? src[1] : src[0];
        dst[2] = image.component >= 3 ? src[2] : src[0];
        dst[3] = image.component == 2 ? src[1] : image.component == 4 ? src[3] : 255;
    }
    return result;
}
}

ModelData ModelLoaderGltf::read(const std::filesystem::path& path) const
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model source;
    std::string warning, error;
    auto extension = path.extension().string();
    // The parent accepts extensions without regard to case.
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const bool loaded = extension == ".glb"
        ? loader.LoadBinaryFromFile(&source, &error, &warning, path.string())
        : loader.LoadASCIIFromFile(&source, &error, &warning, path.string());
    if (!loaded)
        throw std::runtime_error("failed to load glTF: " + path.string() + ": " + error + warning);
    if (!warning.empty())
        LOG_INFO("glTF loader: " << warning);

    // Load the mesh once. Scene nodes can refer to it more than once.
    if (source.meshes.size() != 1 || source.meshes.front().primitives.size() != 1)
        throw std::runtime_error("this sample requires one glTF mesh with one primitive");
    const auto& primitive = source.meshes.front().primitives.front();
    if (primitive.mode != -1 && primitive.mode != TINYGLTF_MODE_TRIANGLES)
        throw std::runtime_error("this sample requires triangle primitives");
    if (!primitive.attributes.contains("POSITION") || !primitive.attributes.contains("TEXCOORD_0") ||
        primitive.indices < 0)
        throw std::runtime_error("this sample requires positions, UVs and indices");

    // The primitive stores accessor indices. Each view reads the corresponding
    // data from the glTF buffer.
    const AccessorView positions(source, primitive.attributes.at("POSITION"));
    const AccessorView uvs(source, primitive.attributes.at("TEXCOORD_0"));
    const AccessorView indices(source, primitive.indices);
    requireFloatAttribute(positions, TINYGLTF_TYPE_VEC3);
    requireFloatAttribute(uvs, TINYGLTF_TYPE_VEC2);
    if (positions.description().count != uvs.description().count ||
        positions.description().count > std::numeric_limits<uint32_t>::max() ||
        indices.description().type != TINYGLTF_TYPE_SCALAR ||
        indices.description().count > std::numeric_limits<uint32_t>::max() ||
        indices.description().count % 3 != 0)
        throw std::runtime_error("invalid glTF triangle data");

    ModelData result;
    // Keep node matrices separate from the vertices so the GPU can apply
    // the appropriate matrix for each draw.
    result.instances = sceneInstances(source);
    glm::vec3 color(1.0F);
    if (primitive.material >= 0)
    {
        const auto& material = source.materials.at(primitive.material);
        result.texture = readBaseColor(source, material);
        const auto& factor = material.pbrMetallicRoughness.baseColorFactor;
        if (factor.size() == 4)
            color = glm::vec3(factor[0], factor[1], factor[2]);
    }

    // Combine positions and UVs into the vertex format used by our pipeline.
    result.vertices.reserve(positions.description().count);
    for (std::size_t i = 0; i < positions.description().count; ++i)
    {
        result.vertices.push_back(ModelVertex{
            .position = {positions.component<float>(i, 0), positions.component<float>(i, 1), positions.component<float>(i, 2)},
            .color = color,
            // glTF UVs already use the image's top-left origin.
            .texCoord = {uvs.component<float>(i, 0), uvs.component<float>(i, 1)}});
    }

    // glTF can store indices in 8, 16 or 32 bits. Convert them to the
    // 32-bit index format used by our Vulkan index buffer.
    result.indices.reserve(indices.description().count);
    for (std::size_t i = 0; i < indices.description().count; ++i)
    {
        uint32_t index;
        switch (indices.description().componentType)
        {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE: index = indices.component<uint8_t>(i); break;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: index = indices.component<uint16_t>(i); break;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT: index = indices.component<uint32_t>(i); break;
        default: throw std::runtime_error("unsupported glTF index component type");
        }
        if (index >= result.vertices.size())
            throw std::runtime_error("glTF index exceeds vertex count");
        result.indices.push_back(index);
    }
    if (result.indices.empty())
        throw std::runtime_error("glTF mesh has no indices");

    LOG_INFO("Loaded glTF with " << result.vertices.size() << " vertices and " << result.indices.size() << " indices.");
    return result;
}
