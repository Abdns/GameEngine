#define SAVE_FILES_PATH "..\\assets\\saves\\"  

internal bool32 SaveGame(game_memory* Memory, const char* Filename, void* Buffer, uint32 BufferSize)
{
    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, SAVE_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, Filename);

    bool32 Written = Memory->PlatformWriteEntireFile(FilePath, 5, Data);

    return Written;
}

internal bool32 LoadGame(game_memory* Memory, const char* Filename)
{
    file_data File = Memory->PlatformReadEntireFile(Filename);
    if (!File.Data)
    {
        return false; 
    }

    Memory->PlatformFreeFileMemory(File.Data);

    return true;
}

internal void EntitySaveFile(sim_entity entity)
{
    char SaveString[256];

    uint32 cursor = AppendString(SaveString, ArrayCount(SaveString), 0, "type: ");
    cursor = AppendString(SaveString, ArrayCount(SaveString), cursor, "Filename");
}
