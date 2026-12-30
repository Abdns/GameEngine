#ifndef SHADERDATA_H
#define SHADERDATA_H

#ifdef __cplusplus
#include "Types.h"
#include "EngineMath.h"

#define float4x4 Matrix4
#define float4   Vector4
#define float3   Vector3
#define float2   Vector2
#define uint     uint32
#define gpu_ptr  uint64
#else
#define gpu_ptr  uint64_t
#endif

#define VERTEX_STRIDE      44
#define RECT_PARAMS_STRIDE 64

#define SURFACE_ATLAS_SIZE  1024
#define SURFACE_MAX_OBJECTS 512
#define SURFACE_MAX_LAMPS   16
#define SURFACE_UNWRAP_SIDE 6
#define SURFACE_LIGHT_DRAWS 5
#define SURFACE_SIDE_COUNT  7
#define SURFACE_SKY_RAYS    16
#define SURFACE_LAMP_RAYS   3
#define SURFACE_SUN_RAY     (SURFACE_SKY_RAYS + SURFACE_LAMP_RAYS)
#define SURFACE_RAY_COUNT   (SURFACE_SUN_RAY + 1)

struct push_constants
{
    gpu_ptr ParamsPtr;
    gpu_ptr GlobalsPtr;
};

struct materia_draw_params
{
    float4 Color;
    gpu_ptr TextureHandles;
    uint TextureCount;
    float Emission;
};

struct draw_params
{
    float4x4 Model;
    materia_draw_params Material;
    gpu_ptr Vertices;
    gpu_ptr Indices;
    uint Surface;
    uint IndexCount;
    uint VertexCount;
    uint DrawPad0;
};

struct surface_projection
{
    float3 Center;
    float  Radius;
    float3 Size;
    float  TexelSize;
    float4 WorldToTexel[3];
    uint   SideTexels[SURFACE_SIDE_COUNT];
    uint   HiddenSides;
    float  UnwrapTexels;
    uint   ProjectionPad0;
    uint   ProjectionPad1;
    uint   ProjectionPad2;
};

struct surface_lamp
{
    float3 Center;
    float  Radius;
    float3 Color;
    float  LampPad0;
};

struct surface_scene
{
    surface_projection Projections[SURFACE_MAX_OBJECTS];
    surface_lamp Lamps[SURFACE_MAX_LAMPS];
    gpu_ptr Hits;
    uint    ObjectCount;
    uint    LampCount;
};

struct surface_pass
{
    uint Source;
    uint Target;
    uint Step;
    uint Last;
    uint MovedSurface;
};

struct frame_globals
{
    float4x4 ViewProj;

    float3 LightDir;
    uint   HeatView;

    float3 CameraPosition;
    float  GlobalsPad1;

    float3 LightColor;
    float  GlobalsPad2;

    float3 SkyColor;
    float  GlobalsPad3;

    gpu_ptr Scene;
    gpu_ptr GlobalsPad4;
};

struct vertex
{
    float3 Position;
    float3 Normal;
    float3 Color;
    float2 UV;
};

struct rect_params
{
    float4 Rect;
    float4 UVRect;
    float4 Tint;

    uint TextureSlot;
    uint RectPad0;
    uint RectPad1;
    uint RectPad2;
};

struct image_params
{
    uint TextureSlot;
    uint ImagePad0;
    uint ImagePad1;
    uint ImagePad2;
};

#ifdef __cplusplus
#undef float4x4
#undef float4
#undef float3
#undef float2
#undef uint
#endif
#undef gpu_ptr

#endif
