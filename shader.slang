struct VSInput {
    [[vk::location(0)]] float3 inPosition;
    [[vk::location(1)]] float3 inColor;
    [[vk::location(2)]] float2 inTexCoord;
    [[vk::location(3)]] float3 inNormal;

    [[vk::location(4)]] float4 modelCol0;
    [[vk::location(5)]] float4 modelCol1;
    [[vk::location(6)]] float4 modelCol2;
    [[vk::location(7)]] float4 modelCol3;
    [[vk::location(8)]] uint textureID;
};

struct DebugVSInput {
    [[vk::location(0)]] float3 inPosition;
    [[vk::location(1)]] float3 inColor;
    [[vk::location(2)]] float2 inTexCoord;
};

struct UniformBuffer {
    float4x4 view;
    float4x4 proj;
    float4 sunDir;
};

[[vk::binding(0, 0)]] // Binding 0, Set 0 (Camera)
ConstantBuffer<UniformBuffer> ubo;

[[vk::binding(0, 1)]] // Binding 0, Set 1 (Bindless Texture Array)
Sampler2D textures[100];

struct VSOutput {
    float4 pos : SV_Position;
    float3 fragColor;
    float2 fragTexCoord;
    float3 worldNormal;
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

    float3 scale = float3(
        length(input.modelCol0.xyz),
        length(input.modelCol1.xyz),
        length(input.modelCol2.xyz)
    );

    float3 localScaledPos = (input.inPosition + 0.5) * scale;
    float3 n = abs(input.inNormal);
    float2 uv;
    if (n.x > n.y && n.x > n.z) {
        uv = localScaledPos.yz;
    } else if (n.y > n.x && n.y > n.z) {
        uv = localScaledPos.xz;
    } else {
        uv = localScaledPos.xy;
    }

    output.pos = mul(ubo.proj, mul(ubo.view, mul(model, float4(input.inPosition, 1.0))));
    output.fragColor = input.inColor;
    output.fragTexCoord = float2(uv.x, 1.0 - uv.y);

    output.worldNormal = normalize(mul((float3x3)model, input.inNormal / (scale * scale)));
    output.textureID = input.textureID;
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {
    float4 texColor = textures[NonUniformResourceIndex(vertIn.textureID)].Sample(vertIn.fragTexCoord);

    float3 N = normalize(vertIn.worldNormal);
    float3 L = normalize(ubo.sunDir.xyz); // Direction pointing TOWARD the sun

    float diffuse = max(dot(N, L), 0.0);
    float light   = ubo.sunDir.w + diffuse * (1.0 - ubo.sunDir.w); // .w = ambient brightness (e.g. 0.2)

    return float4(texColor.rgb * light, texColor.a);
}
