#define SAVE_FILES_PATH "C:\\Users\\Artem\\Desktop\\Engine\\saves\\"

internal bool32 SaveGame(game_memory* Memory, const char* Filename, void* Buffer, uint32 BufferSize)
{
    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, SAVE_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, Filename);

    bool32 Written = Memory->PlatformWriteEntireFile(FilePath, 5, Buffer);

    return Written;
}

internal bool32 LoadGame(game_memory* Memory)
{
    file_data File = Memory->PlatformReadEntireFile(SAVE_FILES_PATH);
    if (!File.Data)
    {
        return false; 
    }

    Parse(File);


    Memory->PlatformFreeFileMemory(File.Data);

    return true;
}

internal void LoadEntity(game_memory* Memory, uint32 id)
{
    char IdBuffer[11];
    char* IdText = UInt32ToAscii(id, IdBuffer);

    char FilePath[256];
    uint32 cursor = AppendString(FilePath, ArrayCount(FilePath), 0, SAVE_FILES_PATH);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, IdText);
    cursor = AppendString(FilePath, ArrayCount(FilePath), cursor, ".txt");


    file_data File = Memory->PlatformReadEntireFile(FilePath);
    if (!File.Data)
    {
        return;
    }

    Parse(File);
    Memory->PlatformFreeFileMemory(File.Data);
}
