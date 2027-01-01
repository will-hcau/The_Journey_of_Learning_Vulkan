struct VertexInput
{
    [[vk::location(0)]] float3 position;
    [[vk::location(1)]] float3 color;
    [[vk::location(2)]] float2 texCoord;
};

struct UniformBufferObject
{
    column_major float4x4 model;
    column_major float4x4 view;
    column_major float4x4 proj;
};

[[vk::binding(0, 0)]]
ConstantBuffer<UniformBufferObject> ubo;

[[vk::binding(1, 0)]]
Sampler2D colorTexture;

struct NodeTransform
{
    column_major float4x4 world;
};

[[vk::push_constant]]
ConstantBuffer<NodeTransform> node;

struct VertexOutput
{
    float3 color;
    float2 texCoord; // Interpolated across the triangle before fragment shading.
    float4 sv_position : SV_Position;
};

[shader("vertex")]
VertexOutput vertMain(VertexInput input)
{
    VertexOutput output;
    const float4 localPosition = float4(input.position, 1.0);
    output.sv_position = mul(ubo.proj, mul(ubo.view, mul(ubo.model, mul(node.world, localPosition))));
    output.texCoord = input.texCoord;
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 fragMain(VertexOutput inVert) : SV_Target
{
    // UVs locate a color in the texture; they are not themselves the output color.
    return colorTexture.Sample(inVert.texCoord) * float4(inVert.color, 1.0);
}
