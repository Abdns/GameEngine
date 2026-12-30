#include "../interop/Surface.h"

[numthreads(8, 8, 1)]
void CSMain(uint2 Texel : SV_DispatchThreadID)
{
    surface_point Point  = LoadPoint(Texel);
    float4        Center = SurfaceImages[Pass.Source][Texel];
    bool          Empty  = Center.a < 0.0;
    float         Reach  = 3.0 * Pass.Step * LoadSurface(TEXTURE_SLOT_SURFACE_NORMAL, Texel).w;

    float4 Sum     = 0.0;
    float  Weights = 0.0;
    for (uint I = 0; I < 9; ++I)
    {
        int2          Offset = int2(I % 3, I / 3) - 1;
        int2          Place  = clamp((int2)Texel + Offset * (int)Pass.Step, 0, SURFACE_ATLAS_SIZE - 1);
        surface_point Other  = LoadPoint(Place);
        float4        Light  = SurfaceImages[Pass.Source][Place];
        if (Light.a < 0.0 || (!Empty && distance(Other.Position, Point.Position) > Reach)) continue;

        float Facing = Empty ? 1.0 : saturate(dot(Other.Normal, Point.Normal));
        float Weight = pow(Facing, 16.0) / ((1 + abs(Offset.x)) * (1 + abs(Offset.y)));
        Sum     += Light * Weight;
        Weights += Weight;
    }

    float4 Result = Weights > 0.0 ? Sum / Weights : float4(Center.rgb, 0.5);
    if (!Empty || Pass.Step > 1) Result.a = Center.a;
    SurfaceImages[Pass.Target][Texel] = Result;
}
