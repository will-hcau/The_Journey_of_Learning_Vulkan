#include "modelLoaderGltf.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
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

        const auto elementSize = static_cast<std::size_t>(componentSize) * components;
        _stride = static_cast<std::size_t>(stride);
        if (view.byteOffset > buffer.size() || view.byteLength > buffer.size() - view.byteOffset ||
            accessor.byteOffset > view.byteLength || _stride < elementSize)
            throw std::runtime_error("glTF accessor exceeds its buffer view");
        const auto available = view.byteLength - accessor.byteOffset;
        if (accessor.count && (available < elementSize || (accessor.count - 1) > (available - elementSize) / _stride))
            throw std::runtime_error("glTF accessor exceeds its buffer view");

        _data = buffer.data() + view.byteOffset + accessor.byteOffset;
        _accessor = &accessor;
    }

    const tinygltf::Accessor& description() const { return *_accessor; }

    template <typename T>
    T component(std::size_t element, std::size_t componentIndex = 0) const
    {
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

ModelTexture readBaseColor(const tinygltf::Model& model, const tinygltf::Material& material)
{
    const auto& info = material.pbrMetallicRoughness.baseColorTexture;
    if (info.index < 0)
        return {}; // White texture lets the base color factor show through.
    if (info.texCoord != 0)
        throw std::runtime_error("this sample requires TEXCOORD_0 for base color");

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

    // Sample 25 loads one primitive in mesh space. Scene nodes and their
    // transforms are introduced in the next sample.
    if (source.meshes.size() != 1 || source.meshes.front().primitives.size() != 1)
        throw std::runtime_error("this sample requires one glTF mesh with one primitive");
    const auto& primitive = source.meshes.front().primitives.front();
    if (primitive.mode != -1 && primitive.mode != TINYGLTF_MODE_TRIANGLES)
        throw std::runtime_error("this sample requires triangle primitives");
    if (!primitive.attributes.contains("POSITION") || !primitive.attributes.contains("TEXCOORD_0") ||
        primitive.indices < 0)
        throw std::runtime_error("this sample requires positions, UVs and indices");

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
    glm::vec3 color(1.0F);
    if (primitive.material >= 0)
    {
        const auto& material = source.materials.at(primitive.material);
        result.texture = readBaseColor(source, material);
        const auto& factor = material.pbrMetallicRoughness.baseColorFactor;
        if (factor.size() == 4)
            color = glm::vec3(factor[0], factor[1], factor[2]);
    }

    result.vertices.reserve(positions.description().count);
    for (std::size_t i = 0; i < positions.description().count; ++i)
    {
        result.vertices.push_back(ModelVertex{
            .position = {positions.component<float>(i, 0), positions.component<float>(i, 1), positions.component<float>(i, 2)},
            .color = color,
            // glTF UVs already use the image's top-left origin.
            .texCoord = {uvs.component<float>(i, 0), uvs.component<float>(i, 1)}});
    }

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
