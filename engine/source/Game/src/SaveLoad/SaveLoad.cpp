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

internal bool32 SaveEntity(game_memory* Memory, const char* Filename, void* Buffer, uint32 BufferSize)
{
    return 1;
}

internal void LoadSaveFile(const char* Filename, void* UserData)
{
    game_memory* Memory = (game_memory*)UserData;

    file_data File = Memory->PlatformReadEntireFile(Filename);
    if (!File.Data)
    {
        return;
    }

    game_state* GameState = (game_state*)Memory->PermanentStorage;
    entity Entity;
    uint32 TextureHandle;
    ReadEntity(File, &GameState->Assets, &Entity, &TextureHandle);


    Memory->PlatformFreeFileMemory(File.Data);
}

internal bool32 LoadGame(game_memory* Memory)
{
    Memory->PlatformForEachFile(ENTITY_FILES_PATH, LoadSaveFile, Memory);
    return true;
}

internal void LoadEntity(game_memory* Memory, uint32 id)
{
    char IdBuffer[11];
    char* IdText = UInt32ToAscii(id, IdBuffer);

    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, ENTITY_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, IdText);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, ".txt");


    file_data File = Memory->PlatformReadEntireFile(FilePath);
    if (!File.Data)
    {
        return;
    }

    game_state* GameState = (game_state*)Memory->PermanentStorage;
    entity Entity;
    uint32 TextureHandle;
    ReadEntity(File, &GameState->Assets, &Entity, &TextureHandle);
    Memory->PlatformFreeFileMemory(File.Data);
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

    uint32 TextureHandle;
    if (ReadPrefab(File, &GameState->Assets, &Storage->Prefabs[Storage->PrefabCount], &TextureHandle))
    {
        ++Storage->PrefabCount;
    }

    Memory->PlatformFreeFileMemory(File.Data);
}

internal bool32 ReadPrefabs(game_memory* Memory)
{
    Memory->PlatformForEachFile(PREFAB_FILES_PATH, LoadPrefabFile, Memory);
    return true;
}
