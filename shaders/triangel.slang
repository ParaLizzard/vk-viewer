// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// bindless.slang
// Implements basic full-screen shader

struct VSOutput
{
    float4 position : SV_Position;
    float2 uv       : TEXCOORD0;
};

[shader("vertex")]
VSOutput vsMain(uint vertexID : SV_VertexID)
{
    VSOutput output;
    output.uv = float2((vertexID << 1) & 2, vertexID & 2);
    output.position = float4(output.uv * 2.0f - 1.0f, 0.0f, 1.0f);
    return output;
}

[shader("fragment")]
float4 fsMain(VSOutput input) : SV_Target0
{
    return float4(input.uv.x, input.uv.y, 0.35f, 1.0f);
}