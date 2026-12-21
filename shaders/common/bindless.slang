// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// bindless.slang
// Defines bindless resources and helpers

#pragma once

enum SamplerID : uint {
    PointClamp    = 0,
    PointWrap     = 1,
    LinearClamp   = 2,
    LinearWrap    = 3,
    Aniso16xClamp = 4,
    Aniso16xWrap  = 5,
    ShadowCompare = 6
};

[[vk::binding(0, 0)]] SamplerState gSamplers[7];
[[vk::binding(1, 0)]] Texture2D    gTextures2D[];

//[[vk::binding(1, 0)]] TextureCube      gTexturesCube[];
//[[vk::binding(1, 0)]] Texture2DArray  gTextures2DArray[];
[[vk::binding(2, 0)]] RWTexture2D<float4> gRWTextures2D[];

#ifdef VKVW_RAY_QUERY
[[vk::binding(3, 0)]] RaytracingAccelerationStructure gSceneTLAS[];
#endif

float4 SampleBindless2D(uint texIndex, SamplerID samplerId, float2 uv) {
    return gTextures2D[NonUniformResourceIndex(texIndex)]
        .Sample(gSamplers[uint(samplerId)], uv);
}