#define SAVE_FILES_PATH   "..\\saves\\"
#define ENTITY_FILES_PATH "..\\saves\\entities\\"
#define PREFAB_FILES_PATH "..\\saves\\prefabs\\"

internal void LoadAssetsFromEnga(game_memory* Memory, game_state* GameState)
{
    file_data EngaFile = Memory->PlatformReadEntireFile(ENGA_PACK_PATH);
    LoadAssetsFromEngaMemory(&GameState->Assets, &GameState->AssetArena, EngaFile.Data, EngaFile.Size);
    Memory->PlatformFreeFileMemory(EngaFile.Data);
}

internal bool32 SaveGame(game_memory* Memory, const char* Filename, void* Buffer, uint32 BufferSize)
{
    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, SAVE_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, Filename);

    bool32 Written = Memory->PlatformWriteEntireFile(FilePath, 5, Buffer);

    return Written;
}

internal bool32 SaveEntity(game_memory* Memory, game_state* GameState, entity* Entity)
{
    material_params* Params = &Entity->MaterialParams;
    uint32 TextureHandle = Params->TextureCount ? Params->TextureHandles[0] : ASSET_HANDLE_NONE;

    char Buffer[1024];
    writer Writer = { Buffer, sizeof(Buffer), 0 };
    if (!WriteEntity(&Writer, &GameState->Assets, Entity, TextureHandle))
    {
        return false;
    }

    char IdBuffer[11];
    char* IdText = UInt32ToAscii(Entity->Id, IdBuffer);

    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, ENTITY_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, IdText);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, ".txt");

    return Memory->PlatformWriteEntireFile(FilePath, Writer.At, Buffer);
}

internal bool32 SavePrefab(game_memory* Memory, game_state* GameState, entity* Entity)
{
    entity_storage* Storage = &GameState->Storage;

    entity Prefab = *Entity;
    Prefab.Id           = 0;
    Prefab.StorageIndex = 0;
    Prefab.Transform    = TransformIdentity();
    if (!Prefab.Name[0])
    {
        uint32 At = AppendString(Prefab.Name, ENTITY_MAX_NAME, 0, "Entity");
        AppendUInt32(Prefab.Name, ENTITY_MAX_NAME, At, Entity->Id);
    }

    material_params* Params = &Prefab.MaterialParams;
    uint32 TextureHandle = Params->TextureCount ? Params->TextureHandles[0] : ASSET_HANDLE_NONE;

    char Buffer[1024];
    writer Writer = { Buffer, sizeof(Buffer), 0 };
    if (!WritePrefab(&Writer, &GameState->Assets, &Prefab, TextureHandle))
    {
        return false;
    }

    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, PREFAB_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, Prefab.Name);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, ".txt");

    if (!Memory->PlatformWriteEntireFile(FilePath, Writer.At, Buffer))
    {
        return false;
    }

    uint32 Slot = Storage->PrefabCount;
    for (uint32 Index = 0; Index < Storage->PrefabCount; ++Index)
    {
        if (StringsAreEqual(Storage->Prefabs[Index].Name, Prefab.Name))
        {
            Slot = Index;
            break;
        }
    }

    if (Slot == Storage->PrefabCount && Storage->PrefabCount < MAX_PREFABS)
    {
        ++Storage->PrefabCount;
    }

    if (Slot < Storage->PrefabCount)
    {
        Storage->Prefabs[Slot] = Prefab;
    }

    return true;
}

internal void LoadEntity(const char* Filename, void* UserData)
{
    game_memory* Memory = (game_memory*)UserData;

    file_data File = Memory->PlatformReadEntireFile(Filename);
    if (!File.Data)
    {
        return;
    }

    game_state* GameState = (game_state*)Memory->PermanentStorage;
    entity_storage* Storage = &GameState->Storage;

    entity EntityProxy;
    uint32 TextureHandle;
    if (ParseEntity(File, &GameState->Assets, &EntityProxy, &TextureHandle))
    {
        entity *Entity = AddEntity(Storage, EntityProxy.Type);
        Entity->Id             = EntityProxy.Id;
        Entity->Transform      = EntityProxy.Transform;
        Entity->MeshHandle     = EntityProxy.MeshHandle;
        Entity->MaterialParams = MatParams(GameState->EntityMaterial, &TextureHandle, 1, Vector4(1, 1, 1, 1));

        if (EntityProxy.Id >= Storage->NextId)
        {
            Storage->NextId = EntityProxy.Id + 1;
        }
    }

    Memory->PlatformFreeFileMemory(File.Data);
}

internal bool32 LoadEntites(game_memory* Memory)
{
    Memory->PlatformForEachFile(ENTITY_FILES_PATH, LoadEntity, Memory);

    return true;
}


internal void LoadPrefabFile(const char* Filename, void* UserData)
{
    game_memory* Memory = (game_memory*)UserData;

    file_data File = Memory->PlatformReadEntireFile(Filename);
    if (!File.Data)
    {
        return;
    }

    game_state* GameState = (game_state*)Memory->PermanentStorage;
    entity_storage* Storage = &GameState->Storage;
    Assert(Storage->PrefabCount < MAX_PREFABS);

    entity* Prefab = &Storage->Prefabs[Storage->PrefabCount];
    uint32 TextureHandle;
    if (ParsePrefab(File, &GameState->Assets, Prefab, &TextureHandle))
    {
        Prefab->MaterialParams = MatParams(GameState->EntityMaterial, &TextureHandle, 1, Vector4(1, 1, 1, 1));
        ++Storage->PrefabCount;
    }

    Memory->PlatformFreeFileMemory(File.Data);
}

internal bool32 LoadPrefabs(game_memory* Memory)
{
    Memory->PlatformForEachFile(PREFAB_FILES_PATH, LoadPrefabFile, Memory);

    return true;
}

internal void LoadEntity2(game_memory* Memory, uint32 id)
{
    char IdBuffer[11];
    char* IdText = UInt32ToAscii(id, IdBuffer);

    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, ENTITY_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, IdText);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, ".txt");

    LoadEntity(FilePath, Memory);
}
