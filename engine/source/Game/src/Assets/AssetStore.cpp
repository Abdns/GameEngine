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

internal uint32 AddMesh(asset_store *Store, render_commands *Commands, loaded_mesh Mesh)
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

    uint32 Handle = Store->MeshCount++;
    Store->Meshes[Handle] = Mesh;
    PushLoadMesh(Commands, Handle, Mesh.Vertices, Mesh.VertexCount, Mesh.Indices, Mesh.IndexCount, Rect3MinMax(Mesh.BoundsMin, Mesh.BoundsMax));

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
