#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "Memory.h"
#include "Strings.h"
#include "Entity.cpp"
#include "AssetStore.cpp"
#include "Material.cpp"

struct entity_storage
{
    uint32  Count;
    uint32  Capacity;
    entity *Entities;
};

struct entity_spawn
{
    entity_type     Type;
    transform       Pose;
    uint32          MeshHandle;
    material_params Params;
    char* Name = 0;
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

internal transform EntityPoseRelativeTo(entity *Entity, Vector3d Origin)
{
    transform Pose;
    Pose.Position    = ToVector3(Entity->Position - Origin);
    Pose.Orientation = Entity->Orientation;
    Pose.Scale       = Entity->Scale;

    return Pose;
}

internal uint32 AddEntity(entity_storage *Storage, const entity_spawn &Spawn)
{
    Assert(Storage->Count < Storage->Capacity);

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
    Entity->Params = Spawn.Params;
    Entity->AnimationHandle = ASSET_HANDLE_NONE;

    return StorageIndex;
}
