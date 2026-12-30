#include "interop/Surface.h"

struct vs_output
{
    float4 Position : SV_Position;
    [[vk::location(0)]] float3 WorldPosition : TEXCOORD0;
    [[vk::location(1)]] float3 WorldNormal   : TEXCOORD1;
    [[vk::location(2)]] float3 Color         : COLOR0;
    [[vk::location(3)]] float  Height        : TEXCOORD2;
    [[vk::location(4)]] nointerpolation float Object : TEXCOORD3;
    [[vk::location(5)]] float2 Unwrap        : TEXCOORD4;
};

struct ps_output
{
    float4 Position : SV_Target0;
    float4 Normal   : SV_Target1;
    float4 Color    : SV_Target2;
    float4 Height   : SV_Target3;
};

static const float2 Shifts[SURFACE_LIGHT_DRAWS] = { float2(0.0, 0.0), float2(-0.2, 0.4), float2(0.2, -0.4), float2(0.4, 0.2), float2(-0.4, -0.2) };

vs_output VSMain(uint corner : SV_VertexID, uint instance : SV_InstanceID)
{
    draw_params params = LoadDrawParams(draw_params);
    vertex v = LoadVertex(params.Vertices, LoadIndex(params.Indices, corner));
    float3 Normal = 0.0;
    for (uint I = 0; I < 3; ++I) Normal += LoadVertex(params.Vertices, LoadIndex(params.Indices, corner - corner % 3 + I)).Normal;

    vs_output output;
    output.WorldPosition = mul(params.Model, float4(v.Position, 1.0)).xyz;
    output.WorldNormal   = TransformNormal((float3x3)params.Model, v.Normal);
    output.Color         = v.Color;

    uint   Object = params.Surface - 1;
    float3 Place  = max(ToTexels(Object, float4(output.WorldPosition, 1.0)), 0.0);
    float3 Facing = CardNormal(Object, TransformNormal((float3x3)params.Model, Normal));
    uint   Axis   = (LongestAxis(Facing) + instance) % 3;
    bool   Back   = Facing[Axis] < 0.0;
    float  Depth  = Place[Axis] / SURFACE_ATLAS_SIZE;
    float  Edge   = Back ? 0.0 : Scene.Projections[Object].Size[Axis];
    bool   Unseen = (Scene.Projections[Object].HiddenSides >> (Axis * 2 + Back) & 1) && abs(Facing[Axis]) > 0.9999 && abs(Place[Axis] - Edge) < 0.25;
    bool   Light  = instance >= 3;
    bool   Unlit  = !Light && (Unseen || Scene.Projections[Object].UnwrapTexels > 0.0);
    bool   Hidden = instance != 0 && abs(Facing[Axis]) < SURFACE_MIN_FACING;
    output.Height   = Place[Axis];
    output.Object   = Unlit ? -(float)params.Surface : (float)params.Surface;
    output.Unwrap   = UnwrapTexel(Object, v.UV);
    output.Position = Hidden ? -1.0 : float4(CardTexel(Object, Axis, Back, Place) / SURFACE_ATLAS_SIZE * 2.0 - 1.0, Back ? Depth : 1.0 - Depth, 1.0);
    if (Light) output.Position = float4((output.Unwrap + Shifts[instance - 3]) / SURFACE_ATLAS_SIZE * 2.0 - 1.0, instance == 3 ? 0.5 : 0.6, 1.0);
    return output;
}

ps_output PSMain(vs_output input)
{
    draw_params params = LoadDrawParams(draw_params);
    float Height = max(input.Height, 0.0);

    ps_output output;
    output.Position = float4(input.WorldPosition, input.Object);
    output.Normal   = float4(SafeNormalize(input.WorldNormal), length(ddx(input.WorldPosition)));
    output.Color    = float4(saturate(input.Color * params.Material.Color.rgb), 0.0);
    if (input.Object < 0.0 && Scene.Projections[params.Surface - 1].UnwrapTexels > 0.0) output.Position.x = PackTexel((uint2)input.Unwrap);
    output.Height   = float4(floor(Height) + 1.0, frac(Height), ddx(input.Height), ddy(input.Height));
    return output;
}
