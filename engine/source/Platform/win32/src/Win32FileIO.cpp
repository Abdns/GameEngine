#include <windows.h>
#include "Types.h"

internal void Win32FreeFileMemory(void *Memory)
{
    if (Memory)
    {
        VirtualFree(Memory, 0, MEM_RELEASE);
    }
}

internal file_data Win32ReadEntireFile(const char *Filename)
{
    file_data file = {};

    HANDLE FileHandle = CreateFileA(Filename, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (FileHandle == INVALID_HANDLE_VALUE)
    {
        return file;
    }

    LARGE_INTEGER FileSize;
    if (GetFileSizeEx(FileHandle, &FileSize))
    {
        uint32 FileSize32 = SafeTruncateUInt64((uint64)FileSize.QuadPart);
        void *Data = VirtualAlloc(0, FileSize32, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (Data)
        {
            DWORD BytesRead = 0;
            if (ReadFile(FileHandle, Data, FileSize32, &BytesRead, 0) && BytesRead == FileSize32)
            {
                file.Data = Data;
                file.Size = FileSize32;
            }
            else
            {
                Win32FreeFileMemory(Data);
            }
        }
    }

    CloseHandle(FileHandle);

    return file;
}

#if ENGINE_INTERNAL

internal bool32 DEBUGPlatformWriteEntireFile(char *Filename, uint32 MemorySize, void *Memory)
{
    HANDLE FileHandle = CreateFileA(Filename, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    Assert(FileHandle != INVALID_HANDLE_VALUE);

    DWORD BytesWritten = 0;
    bool32 Wrote = WriteFile(FileHandle, Memory, MemorySize, &BytesWritten, 0);
    Assert(Wrote && BytesWritten == MemorySize);

    CloseHandle(FileHandle);

    return true;
}

#endif

internal bool32 Win32WriteEntireFile(const char *Filename, uint32 MemorySize, void *Memory)
{
    char FullPath[MAX_PATH];
    char *FilePart = 0;
    DWORD Length = GetFullPathNameA(Filename, ArrayCount(FullPath), FullPath, &FilePart);

    if (!Length || Length >= ArrayCount(FullPath) || !FilePart)
    {
        return false;
    }

    char TempName[MAX_PATH];
    char FirstChar = *FilePart;
    *FilePart = 0;
    UINT Temp = GetTempFileNameA(FullPath, "eng", 0, TempName);
    *FilePart = FirstChar;

    if (!Temp)
    {
        return false;
    }

    HANDLE FileHandle = CreateFileA(TempName, GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);

    if (FileHandle == INVALID_HANDLE_VALUE)
    {
        DeleteFileA(TempName);
        return false;
    }

    DWORD BytesWritten = 0;
    bool32 Wrote = WriteFile(FileHandle, Memory, MemorySize, &BytesWritten, 0) && BytesWritten == MemorySize;
    Wrote = Wrote && FlushFileBuffers(FileHandle);
    CloseHandle(FileHandle);

    if (!Wrote || !MoveFileExA(TempName, FullPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(TempName);
        return false;
    }

    return true;
}
