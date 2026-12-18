struct VSInput {
    [[vk::location(0)]] float3 inPosition;
    [[vk::location(1)]] float3 inColor;
    [[vk::location(2)]] float2 inTexCoord;

    [[vk::location(3)]] float4 modelCol0;
    [[vk::location(4)]] float4 modelCol1;
    [[vk::location(5)]] float4 modelCol2;
    [[vk::location(6)]] float4 modelCol3;
    [[vk::location(7)]] uint textureID;
};

struct DebugVSInput {
    [[vk::location(0)]] float3 inPosition;
    [[vk::location(1)]] float3 inColor;
    [[vk::location(2)]] float2 inTexCoord;
};

struct UniformBuffer {
    float4x4 view;
    float4x4 proj;
};

[[vk::binding(0, 0)]] // Binding 0, Set 0 (Camera)
ConstantBuffer<UniformBuffer> ubo;

[[vk::binding(0, 1)]] // Binding 0, Set 1 (Bindless Texture Array)
Sampler2D textures[100];

struct VSOutput {
    float4 pos : SV_Position;
    float3 fragColor;
    float2 fragTexCoord;
    nointerpolation uint textureID;
};

struct PushConstants {
    float4x4 model;
};

[[vk::push_constant]]
PushConstants push;

[shader("vertex")]
VSOutput vertMain(VSInput input) {
    VSOutput output;
    float4x4 model = transpose(float4x4(
        input.modelCol0,
        input.modelCol1,
        input.modelCol2,
        input.modelCol3
    ));
    output.pos = mul(ubo.proj, mul(ubo.view, mul(model, float4(input.inPosition, 1.0))));
    output.fragColor = input.inColor;
    output.fragTexCoord = input.inTexCoord;
    output.textureID = input.textureID;
    return output;
}

[shader("vertex")]
VSOutput debugVertMain(DebugVSInput input) {
    VSOutput output;
    output.pos = mul(ubo.proj, mul(ubo.view, mul(push.model, float4(input.inPosition, 1.0))));
    output.fragColor = input.inColor;
    output.fragTexCoord = input.inTexCoord;
    output.textureID = 0;
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {
    return textures[NonUniformResourceIndex(vertIn.textureID)].Sample(vertIn.fragTexCoord);
}

[shader("fragment")]
float4 debugFragMain(VSOutput vertIn) : SV_TARGET {
    return float4(vertIn.fragColor, 1.0);
}
