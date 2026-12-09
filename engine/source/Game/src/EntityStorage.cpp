#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "Memory.h"
#include "Strings.h"
#include "Entity.cpp"
#include "AssetStore.cpp"
#include "Material.cpp"

struct entity_list
{
    uint32  Count;
    uint32 *Indices;
};

struct entity_storage
{
    uint32  Count;
    uint32  Capacity;
    entity *Entities;
};

struct entity_spawn_context
{
    entity_storage* Storage;
    memory_arena* MaterialsArena;
    const materials* Materials;
};

struct entity_spawn
{
    entity_type     Type;
    transform       Pose;
    uint32          MeshHandle;
    material_params Params;
    const char* Name = 0;
};

internal void EntityStorageInit(entity_storage *Storage, memory_arena *Arena, uint32 Capacity)
{
    Storage->Capacity  = Capacity;
    Storage->Count     = 1;

    Storage->Entities = PushArray(Arena, Capacity, entity);

    ZeroStruct(Storage->Entities[ENTITY_STORAGE_NONE]);
}

internal entity *GetEntity(entity_storage *Storage, uint32 StorageIndex)
{
    if (StorageIndex == ENTITY_STORAGE_NONE || StorageIndex >= Storage->Count)
    {
        return 0;
    }

    return &Storage->Entities[StorageIndex];
}

internal char *EntityName(entity_storage *Storage, uint32 StorageIndex)
{
    Assert(StorageIndex < Storage->Capacity);

    return Storage->Entities[StorageIndex].Name;
}


internal entity_list GatherEntities(memory_arena *Arena, entity_storage *Storage, Vector3d Center, real32 HalfDim)
{
    entity_list List = {};
    List.Indices = PushArray(Arena, Storage->Count, uint32);

    rectangle3 Bounds = Rect3CenterRadius(Vector3(0.0f, 0.0f, 0.0f), HalfDim);

    for (uint32 StorageIndex = 1; StorageIndex < Storage->Count; ++StorageIndex)
    {
        entity *Entity = &Storage->Entities[StorageIndex];
        if (Entity->Type == Entity_Null)
        {
            continue;
        }

        Vector3 RelativeP = ToVector3(Entity->Position - Center);
        if (Rect3Contains(Bounds, RelativeP))
        {
            List.Indices[List.Count++] = StorageIndex;
        }
    }

    return List;
}

internal transform EntityPoseRelativeTo(entity *Entity, Vector3d Origin)
{
    transform Pose;
    Pose.Position    = ToVector3(Entity->Position - Origin);
    Pose.Orientation = Entity->Orientation;
    Pose.Scale       = Entity->Scale;

    return Pose;
}

internal uint32 AddEntity(const entity_spawn_context &Context, const entity_spawn &Spawn)
{
    const material_params &Params = Spawn.Params;
    Assert(Params.SharedMatIndex < Context.Materials->Count);
    Assert(!Params.TextureCount || Params.TextureHandles);

    memory_arena *MaterialsArena = Context.MaterialsArena;
    Assert(!Params.TextureCount || (memory_size)Params.TextureCount * sizeof(uint32) + GetAlignmentOffset(MaterialsArena, alignof(uint32)) <= MaterialsArena->Size - MaterialsArena->Used);

    entity_storage *Storage = Context.Storage;
    Assert(Storage->Count < Storage->Capacity);
    if (Storage->Count >= Storage->Capacity)
    {
        DebugLog("Entity storage is full (%u entities)\n", Storage->Capacity);
        return ENTITY_STORAGE_NONE;
    }

    uint32 StorageIndex = Storage->Count++;
    entity *Entity = &Storage->Entities[StorageIndex];
    ZeroStruct(*Entity);
    if (Spawn.Name)
    {
        AppendString(Entity->Name, ENTITY_MAX_NAME, 0, Spawn.Name);
    }

    Entity->StorageIndex = StorageIndex;
    Entity->Type = Spawn.Type;
    Entity->Flags = EntityFlag_Visible;
    Entity->Position = ToVector3d(Spawn.Pose.Position);
    Entity->Orientation = Spawn.Pose.Orientation;
    Entity->Scale = Spawn.Pose.Scale;
    Entity->MeshHandle = Spawn.MeshHandle;
    Entity->Params = Params;
    Entity->Params.TextureHandles = 0;
    if (Params.TextureCount)
    {
        uint32 *TextureHandles = PushArrayAligned(MaterialsArena, Params.TextureCount, uint32, alignof(uint32));
        for (uint32 Index = 0; Index < Params.TextureCount; ++Index)
        {
            TextureHandles[Index] = Params.TextureHandles[Index];
        }
        Entity->Params.TextureHandles = TextureHandles;
    }
    Entity->AnimationHandle = ASSET_HANDLE_NONE;

    return StorageIndex;
}
