#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "Memory.h"
#include "Strings.h"
#include "Entity.cpp"
#include "AssetStore.cpp"
#include "Material.cpp"

#define ENTITY_MAX_NAME 32

struct base_entity
{
    Vector3d   Position;
    entity     SimVariant;

    char Name[ENTITY_MAX_NAME];
};

struct entity_storage
{
    uint32      Count;
    uint32      Capacity;
    base_entity *BaseEntities;

    uint32     *FreeIndices;
    uint32      FreeCount;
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

internal void AddSimEntity(base_entity *Entity, uint32 StorageIndex, entity_type Type)
{
    Entity->SimVariant.BaseStorageIndex = StorageIndex;
    Entity->SimVariant.Type            = Type;
    Entity->SimVariant.Pose            = TransformIdentity();
    Entity->SimVariant.Params.SharedMatIndex = MATERIAL_NONE;
    Entity->SimVariant.Params.Color    = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
}

internal void EntityStorageInit(entity_storage *Storage, memory_arena *Arena, uint32 Capacity)
{
    Storage->Capacity  = Capacity;
    Storage->Count     = 1;
    Storage->FreeCount = 0;

    Storage->BaseEntities = PushArray(Arena, Capacity, base_entity);
    Storage->FreeIndices = PushArray(Arena, Capacity, uint32);

    ZeroStruct(Storage->BaseEntities[ENTITY_STORAGE_NONE]);
}

internal base_entity *GetLowEntity(entity_storage *Storage, uint32 StorageIndex)
{
    if (StorageIndex == ENTITY_STORAGE_NONE || StorageIndex >= Storage->Count)
    {
        return 0;
    }

    return &Storage->BaseEntities[StorageIndex];
}

internal char *LowEntityName(entity_storage *Storage, uint32 StorageIndex)
{
    Assert(StorageIndex < Storage->Capacity);

    return Storage->BaseEntities[StorageIndex].Name;
}

internal uint32 FindLowEntityByName(entity_storage *Storage, const char *Name)
{
    Assert(Name && Name[0]);

    for (uint32 Index = 1; Index < Storage->Count; ++Index)
    {
        if (Storage->BaseEntities[Index].SimVariant.Type != Entity_Null && StringsAreEqual(Storage->BaseEntities[Index].Name, Name))
        {
            return Index;
        }
    }

    return ENTITY_STORAGE_NONE;
}

struct entity_list
{
    uint32  Count;
    uint32 *Indices;
};

internal entity_list GatherEntities(memory_arena *Arena, entity_storage *Storage, Vector3d Center, real32 HalfDim)
{
    entity_list List = {};
    List.Indices = PushArray(Arena, Storage->Count, uint32);

    rectangle3 Bounds = Rect3CenterRadius(Vector3(0.0f, 0.0f, 0.0f), HalfDim);

    for (uint32 StorageIndex = 1; StorageIndex < Storage->Count; ++StorageIndex)
    {
        base_entity *Entity = &Storage->BaseEntities[StorageIndex];
        if (Entity->SimVariant.Type == Entity_Null)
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

internal transform EntityPoseRelativeTo(base_entity *Entity, Vector3d Origin)
{
    transform Pose = Entity->SimVariant.Pose;
    Pose.Position = ToVector3(Entity->Position - Origin);

    return Pose;
}

internal uint32 AddLowEntity(entity_storage *Storage, entity_type Type, const char *Name)
{
    uint32 StorageIndex;

    if (Storage->FreeCount)
    {
        StorageIndex = Storage->FreeIndices[--Storage->FreeCount];
    }
    else
    {
        if (Storage->Count >= Storage->Capacity)
        {
            DebugLog("Entity storage is full (%u entities)\n", Storage->Capacity);

            return ENTITY_STORAGE_NONE;
        }

        StorageIndex = Storage->Count++;
    }

    base_entity *Entity = &Storage->BaseEntities[StorageIndex];

    ZeroStruct(*Entity);

    Entity->Name[0]      = 0;

    if (Name)
    {
        AppendString(Entity->Name, ENTITY_MAX_NAME, 0, Name);
    }

    AddSimEntity(Entity, StorageIndex, Type);

    return StorageIndex;
}

internal void RemoveLowEntity(entity_storage *Storage, uint32 StorageIndex)
{
    base_entity *Entity = GetLowEntity(Storage, StorageIndex);
    if (!Entity || Entity->SimVariant.Type == Entity_Null)
    {
        return;
    }

    Entity->SimVariant.Type  = Entity_Null;
    Entity->SimVariant.Flags = 0;
    Entity->Name[0]          = 0;

    Assert(Storage->FreeCount < Storage->Capacity);
    Storage->FreeIndices[Storage->FreeCount++] = StorageIndex;
}


internal uint32 AddEntity(const entity_spawn_context &Context, const entity_spawn &Spawn)
{
    const material_params &Params = Spawn.Params;
    Assert(Params.SharedMatIndex < Context.Materials->Count);
    Assert(!Params.TextureCount || Params.TextureHandles);

    memory_arena *MaterialsArena = Context.MaterialsArena;
    Assert(!Params.TextureCount || (memory_size)Params.TextureCount * sizeof(uint32) + GetAlignmentOffset(MaterialsArena, alignof(uint32)) <= MaterialsArena->Size - MaterialsArena->Used);

    entity_storage *Storage = Context.Storage;
    uint32 StorageIndex = AddLowEntity(Storage, Spawn.Type, Spawn.Name);
    Assert(StorageIndex != ENTITY_STORAGE_NONE);
    if (StorageIndex == ENTITY_STORAGE_NONE) return ENTITY_STORAGE_NONE;

    base_entity *Stored = GetLowEntity(Storage, StorageIndex);
    Stored->Position = ToVector3d(Spawn.Pose.Position);
    entity *Entity = &Stored->SimVariant;
    Entity->Flags = EntityFlag_Visible;
    Entity->Pose = Spawn.Pose;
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
