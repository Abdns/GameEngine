#include "../interop/Surface.h"

uint FindLight(uint Hit)
{
    float4 Struck = LoadSurface(TEXTURE_SLOT_SURFACE_POSITION, UnpackTexel(Hit / 2));
    if (Struck.w >= 0.0) return Hit;

    for (uint I = 0; I < 9; ++I)
    {
        uint2 Texel = UnpackTexel((uint)Struck.x) + (uint2(I, I / 3) + 1) % 3 - 1;
        if (LoadPoint(Texel).Object != SURFACE_NONE) return PackTexel(Texel) * 2 + Hit % 2;
    }
    return Hit | HIT_BACK;
}

[numthreads(8, 8, 1)]
void CSMain(uint3 Id : SV_DispatchThreadID)
{
    uint2 Texel  = Id.xy;
    uint  Ray    = Id.z;
    bool  AnyHit = Ray >= SURFACE_SKY_RAYS;

    surface_point Point = LoadPoint(Texel);
    if (Point.Object == SURFACE_NONE) return;

    uint Hit = TraceRay(Point, SurfaceRay(Texel, Ray, Point), AnyHit);
    RayHit(Texel, Ray) = AnyHit || Hit == HIT_NOTHING ? Hit : FindLight(Hit);
}
