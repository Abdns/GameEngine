#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "Memory.h"
#include "Strings.h"
#include "Entity.cpp"
#include "AssetStore.cpp"
#include "Material.cpp"

#define MAX_ENTITIES 4096
#define MAX_PREFABS  64

struct entity_storage
{
    uint32 Count;
    uint32 NextId;
    entity Entities[MAX_ENTITIES];

    uint32 PrefabCount;
    entity Prefabs[MAX_PREFABS];
};

internal void EntityStorageInit(entity_storage *Storage)
{
    Storage->Count  = 1;
    Storage->NextId = 1;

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
    Assert(StorageIndex < MAX_ENTITIES);

    return Storage->Entities[StorageIndex].Name;
}

internal entity *AddEntity(entity_storage *Storage, entity_type Type)
{
    Assert(Storage->Count < MAX_ENTITIES);

    uint32 StorageIndex = Storage->Count++;
    entity *Entity = &Storage->Entities[StorageIndex];
    ZeroStruct(*Entity);

    Entity->StorageIndex    = StorageIndex;
    Entity->Id              = Storage->NextId++;
    Entity->Type            = Type;
    Entity->Flags           = EntityFlag_Visible;
    Entity->Transform       = TransformIdentity();
    Entity->AnimationHandle = ASSET_HANDLE_NONE;

    return Entity;
}

internal uint32 CopyEntity(entity_storage *Storage, uint32 SourceIndex)
{
    entity *Source = GetEntity(Storage, SourceIndex);

    if (!Source || Storage->Count >= MAX_ENTITIES)
    {
        return ENTITY_STORAGE_NONE;
    }

    uint32 StorageIndex = Storage->Count++;
    entity *Copy = &Storage->Entities[StorageIndex];

    *Copy = *Source;

    Copy->StorageIndex = StorageIndex;
    Copy->Id = Storage->NextId++;

    return StorageIndex;
}

internal entity *SpawnPrefab(entity_storage *Storage, entity *Prefab, Vector3 Position)
{
    entity *Entity = AddEntity(Storage, Prefab->Type);
    Entity->Transform.Position = Position;
    Entity->MeshHandle         = Prefab->MeshHandle;
    Entity->MaterialParams     = Prefab->MaterialParams;
    AppendString(Entity->Name, ENTITY_MAX_NAME, 0, Prefab->Name);

    return Entity;
}
