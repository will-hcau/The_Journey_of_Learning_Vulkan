#include "graphicsPipeline.hpp"

#include <fstream>
#include <stdexcept>

#include "modelVertex.hpp"
#include "logger.hpp"

GraphicsPipeline::GraphicsPipeline(
    const Device& device,
    const Swapchain& swapchain,
    const std::filesystem::path& directory,
    vk::DescriptorSetLayout descriptorSetLayout,
    vk::Format depthFormat,
    vk::SampleCountFlagBits sampleCount)
    : _device(device)
{
    // The vertex and fragment entry points are stored in the same shader module.
    const auto code = readShader(directory / "slang.spv");
    _shaderModule = createShaderModule(_device, code);

    const vk::PipelineShaderStageCreateInfo stages[] = {
        {.stage = vk::ShaderStageFlagBits::eVertex, .module = *_shaderModule, .pName = "vertMain"},
        {.stage = vk::ShaderStageFlagBits::eFragment, .module = *_shaderModule, .pName = "fragMain"}};

    // Match shader locations to interleaved position/UV data in each Vertex.
    const auto bindingDescription = ModelVertex::bindingDescription();
    const auto attributeDescriptions = ModelVertex::attributeDescriptions();
    const vk::PipelineVertexInputStateCreateInfo vertexInput{
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &bindingDescription,
        .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
        .pVertexAttributeDescriptions = attributeDescriptions.data()};

    // Interpret every group of three indices as one triangle.
    const vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};

    // Viewport and scissor values are supplied when commands are recorded.
    const std::vector<vk::DynamicState> dynamicStates = {
        vk::DynamicState::eViewport,
        vk::DynamicState::eScissor};
    const vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data()};
    const vk::PipelineViewportStateCreateInfo viewportState{.viewportCount = 1, .scissorCount = 1};

    // The negative viewport height in CommandBuffer makes these front faces counter-clockwise.
    const vk::PipelineRasterizationStateCreateInfo rasterizer{
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = vk::CullModeFlagBits::eNone,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .lineWidth = 1.0f};

    // The rasterization sample count must match both color and depth attachments.
    const vk::PipelineMultisampleStateCreateInfo multisampling{.rasterizationSamples = sampleCount};

    // The GPU compares each fragment with the stored depth and writes passing depths.
    const vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = vk::True,
        .depthWriteEnable = vk::True,
        .depthCompareOp = vk::CompareOp::eLess,
        .depthBoundsTestEnable = vk::False,
        .stencilTestEnable = vk::False};

    // Write all color channels directly without blending.
    const vk::PipelineColorBlendAttachmentState blendAttachment{
        .colorWriteMask = vk::ColorComponentFlagBits::eR |
                          vk::ColorComponentFlagBits::eG |
                          vk::ColorComponentFlagBits::eB |
                          vk::ColorComponentFlagBits::eA};
    const vk::PipelineColorBlendStateCreateInfo colorBlending{.attachmentCount = 1, .pAttachments = &blendAttachment};

    // Each draw supplies one node world matrix to the vertex shader.
    const vk::PushConstantRange nodeTransformRange{
        .stageFlags = vk::ShaderStageFlagBits::eVertex,
        .offset = 0,
        .size = sizeof(glm::mat4)};
    const vk::PipelineLayoutCreateInfo layoutInfo{
        .setLayoutCount = 1,
        .pSetLayouts = &descriptorSetLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &nodeTransformRange};
    _pipelineLayout = vk::raii::PipelineLayout(_device.logicalDevice(), layoutInfo);

    // Dynamic rendering supplies the swapchain color format through the pNext chain.
    const auto swapchainFormat = swapchain.imageFormat();
    const vk::PipelineRenderingCreateInfo rendering{
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &swapchainFormat,
        .depthAttachmentFormat = depthFormat};

    // This structure connects shader stages, fixed-function state, layout, and rendering format.
    vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> info{
        {.stageCount = 2,
         .pStages = stages,
         .pVertexInputState = &vertexInput,
         .pInputAssemblyState = &inputAssembly,
         .pViewportState = &viewportState,
         .pRasterizationState = &rasterizer,
         .pMultisampleState = &multisampling,
         .pDepthStencilState = &depthStencil,
         .pColorBlendState = &colorBlending,
         .pDynamicState = &dynamicState,
         .layout = *_pipelineLayout},
        rendering};
    _pipeline = vk::raii::Pipeline(
        _device.logicalDevice(), nullptr, info.get<vk::GraphicsPipelineCreateInfo>());
    Logger::log(LogLevel::Debug, "[Pipeline] Graphics pipeline created");

}

std::vector<char> GraphicsPipeline::readShader(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::ate | std::ios::binary);

    if (!file)
        throw std::runtime_error("failed to open shader binary: " + path.string());

    const auto size = file.tellg();
    std::vector<char> code(static_cast<size_t>(size));

    file.seekg(0, std::ios::beg);
    file.read(code.data(), size);

    if (!file)
        throw std::runtime_error("failed to read shader binary: " + path.string());

    return code;
}

vk::raii::ShaderModule GraphicsPipeline::createShaderModule(const Device& device, const std::vector<char>& code)
{
    const vk::ShaderModuleCreateInfo createInfo{
        .codeSize = code.size(),
        .pCode = reinterpret_cast<const uint32_t*>(code.data())};

    return vk::raii::ShaderModule(device.logicalDevice(), createInfo);
}
