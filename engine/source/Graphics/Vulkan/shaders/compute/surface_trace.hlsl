#include "../interop/Surface.h"

[numthreads(8, 8, 1)]
void CSMain(uint3 Id : SV_DispatchThreadID)
{
    uint2 Texel = Id.xy;
    uint  Ray   = Id.z;

    surface_point Point = LoadPoint(Texel);
    if (Point.Object == SURFACE_NONE) return;

    RayHit(Texel, Ray) = TraceRay(Point, SurfaceRay(Texel, Ray, Point), Ray >= SURFACE_SKY_RAYS);
}
