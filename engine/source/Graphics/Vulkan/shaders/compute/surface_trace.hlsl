#include "../interop/Surface.h"

void FindObjects(bool Active, float3 Start, float3 Way, out uint Found[SURFACE_MAX_OBJECTS / 32])
{
    float3 Apex   = WaveActiveSum(Active ? Start : 0.0) / WaveActiveSum(Active ? 1.0 : 0.0);
    float3 Axis   = SafeNormalize(WaveActiveSum(Active ? Way : 0.0));
    float  Spread = WaveActiveMax(Active ? distance(Start, Apex) : 0.0) + 0.01;
    float  Cosine = WaveActiveMin(Active ? dot(Way, Axis) : 1.0) - 0.001;
    float  Sine   = sqrt(max(1.0 - Cosine * Cosine, 0.0));
    for (uint Word = 0; Word < SURFACE_MAX_OBJECTS / 32; ++Word) Found[Word] = 0;
    for (uint Object = WaveGetLaneIndex(); Object < Scene.ObjectCount; Object += WaveGetLaneCount())
    {
        float3 Center = Scene.Projections[Object].Center - Apex;
        float  Along  = dot(Center, Axis);
        float  Beside = sqrt(max(dot(Center, Center) - Along * Along, 0.0));
        float  Reach  = Scene.Projections[Object].Radius + Spread;
        if (Cosine <= 0.0 || (Along > -Reach && Beside * Cosine - Along * Sine < Reach)) Found[Object / 32] |= 1u << (Object % 32);
    }
    for (uint Index = 0; Index * 32 < Scene.ObjectCount; ++Index) Found[Index] = WaveActiveBitOr(Found[Index]);
}

uint FindLight(uint Hit)
{
    float4 Struck = LoadSurface(TEXTURE_SLOT_SURFACE_POSITION, UnpackTexel(Hit / 2));
    if (Struck.w >= 0.0 || Scene.Projections[(uint)-Struck.w - 1].UnwrapTexels == 0.0) return Hit;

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

    surface_point Point  = LoadPoint(Texel);
    bool          Active = Point.Object != SURFACE_NONE;
    if (!Active) Point.Object = 0;

    float3      Start = RayOrigin(Point);
    surface_ray Path  = SurfaceRay(Texel, Ray, Point);
    if (Active && AnyHit && all(Path.Light <= 0.0))
    {
        RayHit(Texel, Ray) = HIT_BACK;
        Active = false;
    }
    if (Active && Pass.MovedSurface)
    {
        uint  Known  = RayHit(Texel, Ray);
        float Struck = abs(LoadSurface(TEXTURE_SLOT_SURFACE_POSITION, UnpackTexel(Known / 2)).w);
        bool  Lost   = Known != HIT_NOTHING && (Struck == 0.0 || Struck == Pass.MovedSurface);
        bool  Meets  = (Known == HIT_NOTHING || !AnyHit) && MeetsBall(Pass.MovedSurface - 1, Start, Path.Direction);
        Active = Point.Object == Pass.MovedSurface - 1 || Lost || Meets;
    }
    if (!WaveActiveAnyTrue(Active)) return;

    uint Found[SURFACE_MAX_OBJECTS / 32];
    FindObjects(Active, Start, Path.Direction, Found);
    if (!Active) return;

    uint Hit = HIT_NOTHING;
    for (uint Word = 0; Word * 32 < Scene.ObjectCount; ++Word)
    {
        for (uint Bits = Found[Word]; Bits != 0 && !(AnyHit && Hit != HIT_NOTHING); Bits &= Bits - 1)
        {
            TraceObject(Word * 32 + firstbitlow(Bits), Point, Start, Path.Direction, AnyHit, Hit, Path.Length);
        }
    }
    RayHit(Texel, Ray) = AnyHit || Hit == HIT_NOTHING ? Hit : FindLight(Hit);
}
