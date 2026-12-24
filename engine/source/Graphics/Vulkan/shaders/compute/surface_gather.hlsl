#include "../interop/Surface.h"

float4 HitLight(uint2 Texel, uint Ray)
{
    uint Hit = RayHit(Texel, Ray);
    if (Hit == HIT_NOTHING) return float4(Globals.SkyColor, 0.0);
    return Hit & HIT_BACK ? float4(0.0, 0.0, 0.0, 1.0) : float4(SurfaceImages[Pass.Source][HitTexel(Hit)].rgb, 0.0);
}

[numthreads(8, 8, 1)]
void CSMain(uint2 Texel : SV_DispatchThreadID)
{
    surface_point Point = LoadPoint(Texel);
    if (Point.Object == SURFACE_NONE)
    {
        SurfaceImages[SURFACE_IMAGE_GATHERED][Texel] = -1.0;
        return;
    }

    float4 Sky = 0.0;
    for (uint Ray = 0; Ray < SURFACE_SKY_RAYS; ++Ray) Sky += HitLight(Texel, Ray);

    float3 Light = Sky.rgb / SURFACE_SKY_RAYS;
    for (uint Lamp = SURFACE_SKY_RAYS; Lamp < SURFACE_SUN_RAY; ++Lamp)
    {
        if (RayHit(Texel, Lamp) == HIT_NOTHING) Light += SurfaceRay(Texel, Lamp, Point).Light;
    }

    float  Sun      = RayHit(Texel, SURFACE_SUN_RAY) == HIT_NOTHING ? 1.0 : 0.0;
    float3 SunLight = SurfaceRay(Texel, SURFACE_SUN_RAY, Point).Light * Sun;
    float3 Color    = min(LoadSurface(TEXTURE_SLOT_SURFACE_COLOR, Texel).rgb, 0.95);
    bool   Buried   = Sky.w > SURFACE_SKY_RAYS / 2;
    SurfaceImages[Pass.Target][Texel]            = float4(Color * (Light + SunLight), 0.0);
    SurfaceImages[SURFACE_IMAGE_GATHERED][Texel] = float4(Light, Buried ? -1.0 : Sun);
}
