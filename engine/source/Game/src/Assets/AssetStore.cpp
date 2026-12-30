#pragma once

#include "Types.h"
#include "Memory.h"
#include "Strings.h"
#include "EngineMath.h"
#include "EngaFormat.h"
#include "RenderCommands.h"

#define ASSET_HANDLE_NONE 0xFFFFFFFF

struct loaded_skin
{
    uint32             BindPoseCount;
    enga_skin_vertex  *VertexWeights;
    enga_bone_binding *BindPose;
    char               Skeleton[ENGA_MAX_ASSET_NAME];
    uint32             SkeletonHandle;
    uint32            *BindPoseBones;
};

#define UNWRAP_CHECK_TEXELS 256

struct loaded_mesh
{
    char Name[ENGA_MAX_ASSET_NAME];
    uint32 VertexCount;
    uint32 IndexCount;
    enga_vertex      *Vertices;
    uint32           *Indices;
    loaded_skin Skin;
    Vector3 BoundsMin;
    Vector3 BoundsMax;
};

struct loaded_image
{
    char Name[ENGA_MAX_ASSET_NAME];
    void *Pixels;
    uint32 Width;
    uint32 Height;
    bool32 SRGB;
    image_format Format;
};

struct loaded_skeleton
{
    char Name[ENGA_MAX_ASSET_NAME];
    uint32 BoneCount;
    enga_bone *Bones;
};

struct loaded_animation
{
    char Name[ENGA_MAX_ASSET_NAME];
    char Skeleton[ENGA_MAX_ASSET_NAME];
    uint32 SkeletonHandle;
    uint32 BoneCount;
    uint32 FrameCount;
    real32 FramesPerSecond;
    transform *Frames;
};

struct asset_store
{
    file_data File;

    loaded_mesh  Meshes[CommandCapacity(Load_Mesh)];
    loaded_image Textures[CommandCapacity(Load_Texture)];
    loaded_image Cubemaps[CommandCapacity(Load_Cubemap)];

    loaded_skeleton  *Skeletons;
    loaded_animation *Animations;

    uint32 MeshCount;
    uint32 TextureCount;
    uint32 CubemapCount;
    uint32 SkeletonCount;
    uint32 AnimationCount;
};

inline Vector3 EngaVertexPosition(enga_vertex *Vertex)
{
    return Vector3(Vertex->Pos[0], Vertex->Pos[1], Vertex->Pos[2]);
}

template <typename asset>
internal uint32 AssetHandleByName(asset *Assets, uint32 Count, const char *Name)
{
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        if (StringsAreEqual(Assets[Index].Name, Name))
        {
            return Index;
        }
    }

    return ASSET_HANDLE_NONE;
}

internal uint32 GetAssetMeshHandle(asset_store *Store, const char *Name)
{
    uint32 Handle = AssetHandleByName(Store->Meshes, Store->MeshCount, Name);
    Assert(Handle != ASSET_HANDLE_NONE);
    return Handle;
}

internal uint32 GetAssetTextureHandle(asset_store *Store, const char *Name)
{
    uint32 Handle = AssetHandleByName(Store->Textures, Store->TextureCount, Name);
    Assert(Handle != ASSET_HANDLE_NONE);
    return Handle;
}

internal uint32 GetAssetCubemapHandle(asset_store *Store, const char *Name)
{
    uint32 Handle = AssetHandleByName(Store->Cubemaps, Store->CubemapCount, Name);
    Assert(Handle != ASSET_HANDLE_NONE);
    return Handle;
}

internal uint32 GetAssetSkeletonHandle(asset_store *Store, const char *Name)
{
    uint32 Handle = AssetHandleByName(Store->Skeletons, Store->SkeletonCount, Name);
    Assert(Handle != ASSET_HANDLE_NONE);
    return Handle;
}

internal uint32 GetAssetAnimationHandle(asset_store *Store, const char *Name)
{
    uint32 Handle = AssetHandleByName(Store->Animations, Store->AnimationCount, Name);
    Assert(Handle != ASSET_HANDLE_NONE);
    return Handle;
}

internal real32 UnwrapSize(loaded_mesh *Mesh)
{
    local_persist uint8 Used[UNWRAP_CHECK_TEXELS][UNWRAP_CHECK_TEXELS];
    ZeroArray(ArrayCount(Used), Used);

    real32 Surface = 0.0f, Unwrapped = 0.0f, Missing = 0.0f;
    for (uint32 Index = 0; Index < Mesh->IndexCount; Index += 3)
    {
        enga_vertex *A = &Mesh->Vertices[Mesh->Indices[Index]];
        enga_vertex *B = &Mesh->Vertices[Mesh->Indices[Index + 1]];
        enga_vertex *C = &Mesh->Vertices[Mesh->Indices[Index + 2]];
        Vector3 Start  = Vector3(A->UV[0], A->UV[1], 0.0f);
        Vector3 U      = Vector3(B->UV[0], B->UV[1], 0.0f) - Start;
        Vector3 V      = Vector3(C->UV[0], C->UV[1], 0.0f) - Start;
        real32  Double = U.X * V.Y - U.Y * V.X;
        real32  Area   = 0.5f * Length(Cross(EngaVertexPosition(B) - EngaVertexPosition(A), EngaVertexPosition(C) - EngaVertexPosition(A)));
        Surface   += Area;
        Unwrapped += 0.5f * Abs(Double);
        if (Abs(Double) < 1.0e-12f)
        {
            Missing += Area;
            continue;
        }

        uint32 MinX = (uint32)(UNWRAP_CHECK_TEXELS * Clamp01(Start.X + Minimum(0.0f, Minimum(U.X, V.X))));
        uint32 MinY = (uint32)(UNWRAP_CHECK_TEXELS * Clamp01(Start.Y + Minimum(0.0f, Minimum(U.Y, V.Y))));
        uint32 MaxX = (uint32)(UNWRAP_CHECK_TEXELS * Clamp01(Start.X + Maximum(0.0f, Maximum(U.X, V.X))));
        uint32 MaxY = (uint32)(UNWRAP_CHECK_TEXELS * Clamp01(Start.Y + Maximum(0.0f, Maximum(U.Y, V.Y))));
        for (uint32 Y = MinY; Y <= MaxY && Y < UNWRAP_CHECK_TEXELS; ++Y)
        {
            for (uint32 X = MinX; X <= MaxX && X < UNWRAP_CHECK_TEXELS; ++X)
            {
                Vector3 P    = Vector3((X + 0.5f) / UNWRAP_CHECK_TEXELS, (Y + 0.5f) / UNWRAP_CHECK_TEXELS, 0.0f) - Start;
                real32  OnU  = (P.X * V.Y - P.Y * V.X) / Double;
                real32  OnV  = (U.X * P.Y - U.Y * P.X) / Double;
                if (OnU < 0.001f || OnV < 0.001f || OnU + OnV > 0.999f) continue;
                if (Used[Y][X]) return 0.0f;
                Used[Y][X] = 1;
            }
        }
    }
    return Missing < 0.01f * Surface ? SquareRoot(Surface / Unwrapped) : 0.0f;
}

internal real32 VertexDistance(loaded_mesh *Mesh, uint32 A, uint32 B)
{
    if (B == Mesh->VertexCount) return REAL32_LARGE;
    return Length(EngaVertexPosition(&Mesh->Vertices[A]) - EngaVertexPosition(&Mesh->Vertices[B]));
}

internal uint32 *FindSeams(memory_arena *Arena, loaded_mesh *Mesh)
{
    uint32  Count   = Mesh->VertexCount;
    uint32 *Nearest = PushArray(Arena, 2 * Count, uint32);
    uint32 *Copy    = Nearest + Count;

    temporary_memory Temp = BeginTemporaryMemory(Arena);
    uint32 *Slots = PushArray(Arena, 2 * Count, uint32);
    ZeroArray(2 * Count, Slots);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        enga_vertex *Vertex = &Mesh->Vertices[Index];
        uint32       Slot   = 0;
        for (uint32 Axis = 0; Axis < 3; ++Axis) Slot = Slot * 73856093 + (uint32)RoundReal32ToInt32(4096.0f * Vertex->Pos[Axis]);
        for (Slot %= 2 * Count; Slots[Slot]; Slot = (Slot + 1) % (2 * Count))
        {
            enga_vertex *Other = &Mesh->Vertices[Slots[Slot] - 1];
            real32       Turn  = Other->Normal[0] * Vertex->Normal[0] + Other->Normal[1] * Vertex->Normal[1] + Other->Normal[2] * Vertex->Normal[2];
            if (Turn > 0.9f && VertexDistance(Mesh, Index, Slots[Slot] - 1) < 0.00001f) break;
        }
        uint32 First = Slots[Slot] ? Slots[Slot] - 1 : Index;
        Slots[Slot]  = First + 1;
        Copy[Index]  = First == Index ? Index : Copy[First];
        Copy[First]  = Index;
    }

    uint32 *Reached = Slots;
    ZeroArray(Count, Reached);
    for (uint32 Index = 0; Index < Count; ++Index) Nearest[Index] = Copy[Index] == Index ? Count : Index;
    for (uint32 Sweep = 1, Last = 0; Sweep <= Last + 1; ++Sweep)
    {
        for (uint32 Corner = 0; Corner < Mesh->IndexCount; ++Corner)
        {
            uint32 Ends[2] = { Mesh->Indices[Corner], Mesh->Indices[Corner % 3 == 2 ? Corner - 2 : Corner + 1] };
            for (uint32 Side = 0; Side < 2; ++Side)
            {
                uint32 From = Ends[Side], To = Ends[1 - Side];
                if (Reached[From] + 1 < Sweep || Nearest[From] == Nearest[To] ||
                    VertexDistance(Mesh, To, Nearest[From]) >= VertexDistance(Mesh, To, Nearest[To])) continue;

                Nearest[To] = Nearest[From];
                Reached[To] = Last = Sweep;
            }
        }
    }
    EndTemporaryMemory(Temp);

    for (uint32 Index = 0; Index < Count; ++Index) if (Nearest[Index] == Count) Nearest[Index] = Index;
    return Nearest;
}

internal uint32 AddMesh(asset_store *Store, memory_arena *Arena, render_commands *Commands, loaded_mesh Mesh)
{
    Assert(Store->MeshCount < ArrayCount(Store->Meshes));

    Mesh.BoundsMin = Vector3( REAL32_LARGE,  REAL32_LARGE,  REAL32_LARGE);
    Mesh.BoundsMax = Vector3(-REAL32_LARGE, -REAL32_LARGE, -REAL32_LARGE);
    for (uint32 VertexIndex = 0; VertexIndex < Mesh.VertexCount; ++VertexIndex)
    {
        Vector3 P = EngaVertexPosition(&Mesh.Vertices[VertexIndex]);
        for (int Axis = 0; Axis < 3; ++Axis)
        {
            Mesh.BoundsMin.Elements[Axis] = Minimum(Mesh.BoundsMin.Elements[Axis], P.Elements[Axis]);
            Mesh.BoundsMax.Elements[Axis] = Maximum(Mesh.BoundsMax.Elements[Axis], P.Elements[Axis]);
        }
    }

    real32  Unwrap = UnwrapSize(&Mesh);
    uint32 *Seams  = Unwrap > 0.0f ? FindSeams(Arena, &Mesh) : 0;

    uint32 Handle = Store->MeshCount++;
    Store->Meshes[Handle] = Mesh;
    PushLoadMesh(Commands, Handle, Mesh.Vertices, Mesh.VertexCount, Mesh.Indices, Mesh.IndexCount, Rect3MinMax(Mesh.BoundsMin, Mesh.BoundsMax), Unwrap, Seams);

    return Handle;
}

internal uint32 AddTexture(asset_store *Store, render_commands *Commands, loaded_image Image)
{
    Assert(Store->TextureCount < ArrayCount(Store->Textures));

    uint32 Handle = Store->TextureCount++;
    Store->Textures[Handle] = Image;
    PushLoadTexture(Commands, Handle, Image.Pixels, Image.Width, Image.Height, Image.SRGB, Image.Format);

    return Handle;
}

internal uint32 AddCubemap(asset_store *Store, render_commands *Commands, loaded_image Image)
{
    Assert(Store->CubemapCount < ArrayCount(Store->Cubemaps));

    uint32 Handle = Store->CubemapCount++;
    Store->Cubemaps[Handle] = Image;
    PushLoadCubemap(Commands, Handle, Image.Pixels, Image.Width, Image.Format);

    return Handle;
}

#include "AssetReadWrite.cpp"
#include "Animations.cpp"
