#ifndef RENDERDESCRIPTION_H
#define RENDERDESCRIPTION_H

#include "Types.h"
#include "EngineMath.h"
#include "ImageFormat.h"

#define TEXTURE_NONE 0xFFFFFFFF
#define MATERIAL_NONE 0xFFFFFFFF

enum pipeline_type
{
    Pipeline_Unlit = 0,
    Pipeline_Lit,
    Pipeline_Post,
    Pipeline_UI,
    Pipeline_UIRect,
    Pipeline_Surface,
    Pipeline_Count,

    Pipeline_MeshCount = Pipeline_Post,
};

constexpr const char* pipline_shader(pipeline_type type)
{
    switch (type)
    {
        case Pipeline_Unlit:  return "unlit";
        case Pipeline_Lit:    return "lit";
        case Pipeline_Post:   return "post";
        case Pipeline_UI:     return "UI";
        case Pipeline_UIRect: return "uirect";
        case Pipeline_Surface: return "surface";
        default:              return "";
    }
}

enum cull_mode
{
    Cull_None = 0,
    Cull_Back,
    Cull_Front,
};

enum blend_mode
{
    Blend_Opaque = 0,
    Blend_Alpha,
};

enum render_queue
{
    Queue_Opaque = 0,
    Queue_Transparent = 100,
    Queue_Overlay = 200,

    Queue_Count,
};

struct pipline_state
{
    cull_mode    CullMode;
    blend_mode   BlendMode;
    bool32       DepthTest;
    bool32       DepthWrite;
};

uint16 PiplineStateHash(pipline_state State)
{
    uint16 Hash = 0;

    Hash |= ((uint16)State.CullMode & 0xF) << 0;
    Hash |= ((uint16)State.BlendMode & 0xF) << 4;
    Hash |= ((uint16)State.DepthTest & 0xF) << 8;
    Hash |= ((uint16)State.DepthWrite & 0xF) << 12;

    return Hash;
}

#define MAX_MATERIAL_TEXTURES 4

struct material_params
{
    uint32 MatIndex;

    Vector4 Color;
    uint32 TextureCount;
    uint32 TextureHandles[MAX_MATERIAL_TEXTURES];
    real32 Emission;
};

struct material
{
    pipeline_type Pipeline;
    pipline_state PiplineState;
    render_queue Queue;
    uint32 PropPack;
};

struct directional_light
{
    Vector4 Color;
    Vector3 Direction;
    real32  Intensity;
};

#endif
