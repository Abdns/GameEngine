#ifndef SURFACE_H
#define SURFACE_H

#include "ShaderResources.h"

#define SURFACE_NONE       0xFFFFFFFF
#define SURFACE_MIN_FACING 0.35
#define SURFACE_SEAM_FADE  1.5

#define HIT_NOTHING 0
#define HIT_BACK    1
#define RAY_FAR     1e30

static const float PI = 3.14159265358979323846;
static const frame_globals Globals = LoadGlobals(pc.GlobalsPtr);

#define Scene                    vk::BufferPointer<surface_scene, 16>(Globals.Scene).Get()
#define Pass                     vk::BufferPointer<surface_pass, 16>(pc.ParamsPtr).Get()
#define WorldToTexel(Object)     float3x4(Scene.Projections[Object].WorldToTexel[0], Scene.Projections[Object].WorldToTexel[1], Scene.Projections[Object].WorldToTexel[2])
#define RayHit(Texel, Ray)       vk::BufferPointer<uint, 4>(Scene.Hits + 4 * (uint64_t)((Ray) * SURFACE_ATLAS_SIZE * SURFACE_ATLAS_SIZE + PackTexel(Texel))).Get()

struct surface_point
{
    float3 Position;
    float3 Normal;
    uint   Object;
};

struct surface_ray
{
    float3 Direction;
    float  Length;
    float3 Light;
};

float3 SafeNormalize(float3 v)
{
    return v * rsqrt(max(dot(v, v), 1e-20));
}

float3 TransformNormal(float3x3 Model, float3 Normal)
{
    float3x3 Cofactors = float3x3(cross(Model[1], Model[2]), cross(Model[2], Model[0]), cross(Model[0], Model[1]));
    return mul(Cofactors, Normal) * (dot(Model[0], Cofactors[0]) < 0.0 ? -1.0 : 1.0);
}

uint PackTexel(uint2 Texel)
{
    return Texel.y * SURFACE_ATLAS_SIZE + Texel.x;
}

uint2 UnpackTexel(uint Texel)
{
    return uint2(Texel % SURFACE_ATLAS_SIZE, Texel / SURFACE_ATLAS_SIZE);
}

float4 LoadSurface(uint Slot, int2 Texel)
{
    return Tex[Slot].Load(int3(clamp(Texel, 0, SURFACE_ATLAS_SIZE - 1), 0));
}

surface_point LoadPoint(int2 Texel)
{
    float4 Position = LoadSurface(TEXTURE_SLOT_SURFACE_POSITION, Texel);
    surface_point Point = { Position.xyz, LoadSurface(TEXTURE_SLOT_SURFACE_NORMAL, Texel).xyz, (uint)max(Position.w, 0.0) - 1 };
    return Point;
}

float3 RayOrigin(surface_point Point)
{
    return Point.Position + Point.Normal * (0.25 * Scene.Projections[Point.Object].TexelSize);
}

float3 ToTexels(uint Object, float4 Place)
{
    return mul(WorldToTexel(Object), Place);
}

float3 CardNormal(uint Object, float3 Normal)
{
    return SafeNormalize(TransformNormal((float3x3)WorldToTexel(Object), Normal));
}

uint LongestAxis(float3 V)
{
    float3 A = abs(V);
    return A.x >= A.y && A.x >= A.z ? 0 : (A.y >= A.z ? 1 : 2);
}

float3 Turn(float3 V, uint Axis)
{
    return float3(V[(Axis + 1) % 3], V[(Axis + 2) % 3], V[Axis]);
}

float2 UnwrapTexel(uint Object, float2 UV)
{
    return UnpackTexel(Scene.Projections[Object].SideTexels[SURFACE_UNWRAP_SIDE]) + UV * Scene.Projections[Object].UnwrapTexels;
}

float2 CardTexel(uint Object, uint Axis, bool Back, float3 Place)
{
    return UnpackTexel(Scene.Projections[Object].SideTexels[Axis * 2 + Back]) + Turn(Place, Axis).xy;
}

void TraceCards(uint Object, uint Axis, float3 Origin, float3 Direction, float3 Inverse, float T, float End, float SkipBack,
                inout uint Hit, inout float HitDistance)
{
    int2   Size  = (int2)Turn(Scene.Projections[Object].Size, Axis).xy;
    int2   Pixel = clamp((int2)floor(Origin.xy + Direction.xy * T), 0, Size - 1);
    int2   Step  = select(Inverse.xy > 0.0, 1, -1);
    float2 Next  = max(T, (Pixel + max(Step, 0) - Origin.xy) * Inverse.xy);
    while (T < min(End, HitDistance) && all(Pixel >= 0) && all(Pixel < Size))
    {
        float Exit = min(Next.x, Next.y);
        for (uint Side = 0; Side < 2; ++Side)
        {
            uint2  Texel  = UnpackTexel(Scene.Projections[Object].SideTexels[Axis * 2 + Side]) + Pixel;
            float4 Height = Tex[TEXTURE_SLOT_SURFACE_HEIGHT].Load(int3(Texel, 0));
            float  Rate   = Direction.z - dot(Height.zw, Direction.xy);
            float  Time   = (Height.x - 1.0 + Height.y + dot(Height.zw, Origin.xy - Pixel - 0.5) - Origin.z) / Rate;
            bool   Back   = (Rate > 0.0) == (Side == 0);
            if (Height.x == 0.0 || !(Time >= T && Time <= Exit && Time > (Back ? SkipBack : 0.0) && Time < min(End, HitDistance))) continue;

            HitDistance = Time;
            Hit         = PackTexel(Texel) * 2 + Back;
        }

        bool2 Crossed = Next <= Exit;
        Pixel += select(Crossed, Step, 0);
        Next  += select(Crossed, abs(Inverse.xy), 0.0);
        T      = Exit;
    }
}

bool MeetsBall(uint Object, float3 Start, float3 Way)
{
    float3 Center = Scene.Projections[Object].Center - Start;
    float  Along  = max(dot(Center, Way), 0.0);
    return dot(Center, Center) - Along * Along <= Scene.Projections[Object].Radius * Scene.Projections[Object].Radius;
}

void TraceObject(uint Object, surface_point Point, float3 Start, float3 Way, bool AnyHit, inout uint Hit, inout float Length)
{
    if (!MeetsBall(Object, Start, Way)) return;

    float3 Center    = Scene.Projections[Object].Center - Start;
    float  Radius    = Scene.Projections[Object].Radius;
    float  Texel     = Scene.Projections[Object].TexelSize;
    float  Middle    = dot(Center, Way);
    float3 Origin    = ToTexels(Object, float4(Start, 1.0));
    float3 Direction = ToTexels(Object, float4(Way, 0.0));
    float3 Inverse   = 1.0 / select(abs(Direction) < 1e-12, 1e-12, Direction);
    float3 A         = (-0.001 - Origin) * Inverse;
    float3 B         = (Scene.Projections[Object].Size + 0.001 - Origin) * Inverse;
    float3 Near      = min(A, B);
    float3 Far       = max(A, B);
    float  Half      = sqrt(max(Radius * Radius - dot(Center, Center) + Middle * Middle, 0.0)) + 2.0 * Texel;
    float  Entry     = max(0.0, max(Near.x, max(Near.y, Near.z)));
    uint   EntryAxis = Entry == Near.x ? 0 : (Entry == Near.y ? 1 : 2);
    float  End       = min(Middle + Half, min(Far.x, min(Far.y, Far.z)));
    Entry = max(Entry, Middle - Half);
    if (Entry >= min(End, Length)) return;

    float SkipBack = Object == Point.Object ? 2.5 * Texel : 0.0;
    for (uint I = 0; I < 3 && !(AnyHit && Hit != HIT_NOTHING); ++I)
    {
        uint Axis = (EntryAxis + I) % 3;
        TraceCards(Object, Axis, Turn(Origin, Axis), Turn(Direction, Axis), Turn(Inverse, Axis), Entry, End, SkipBack, Hit, Length);
    }
}

uint TraceRay(surface_point Point, surface_ray Ray, bool AnyHit)
{
    float3 Start = RayOrigin(Point);
    uint   Hit   = HIT_NOTHING;
    for (uint Object = 0; Object < Scene.ObjectCount && !(AnyHit && Hit != HIT_NOTHING); ++Object)
    {
        TraceObject(Object, Point, Start, Ray.Direction, AnyHit, Hit, Ray.Length);
    }
    return Hit;
}

float3 SpherePoint(float2 Random)
{
    float  Z = 1.0 - 2.0 * Random.x;
    float2 Circle;
    sincos(2.0 * PI * Random.y, Circle.y, Circle.x);
    return float3(sqrt(max(1.0 - Z * Z, 0.0)) * Circle, Z);
}

float2 SamplePoint(uint Index)
{
    return frac(0.5 + (float)Index * float2(0.7548776662, 0.5698402910));
}

surface_ray SurfaceRay(uint2 Texel, uint Ray, surface_point Point)
{
    surface_ray Result = { SafeNormalize(Globals.LightDir), RAY_FAR, Globals.LightColor / PI };
    if (Ray < SURFACE_SKY_RAYS)
    {
        uint2  Bit    = Texel % 2 * 16 + Texel / 2 % 2 * 4 + Texel / 4 % 2;
        float2 Random = (float2(Ray % 4, Ray / 4) + SamplePoint(Bit.y * 2 + Bit.x)) / 4.0;
        Result.Direction = SafeNormalize(Point.Normal * 1.001 + SpherePoint(Random));
    }
    else if (Ray < SURFACE_SUN_RAY)
    {
        uint         Index  = (Texel.y % 8 * 8 + Texel.x % 8) * SURFACE_LAMP_RAYS + Ray;
        surface_lamp Lamp   = Scene.Lamps[Index % max(Scene.LampCount, 1)];
        float3       Center = Lamp.Center - RayOrigin(Point);
        Result.Direction = SafeNormalize(Center + Lamp.Radius * SpherePoint(SamplePoint(Index)));
        Result.Length    = length(Center) - Lamp.Radius;
        Result.Light     = Lamp.Color * saturate(Lamp.Radius * Lamp.Radius / dot(Center, Center)) * Scene.LampCount / SURFACE_LAMP_RAYS;
    }
    Result.Light *= saturate(dot(Point.Normal, Result.Direction));
    return Result;
}

#endif
