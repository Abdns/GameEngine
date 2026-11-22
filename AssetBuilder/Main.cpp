#include "Win32FileIO.cpp"
#include "AssetBuilder.cpp"

int main(int ArgCount, char **Args)
{
    const char *Path = (ArgCount > 1) ? Args[1] : ENGA_PACK_PATH;
    file_data Pack = BuildAssetPack();
    if (!Pack.Data)
    {
        return 1;
    }

    bool32 Written = Win32WriteEntireFile(Path, Pack.Size, Pack.Data);
    Win32FreeFileMemory(Pack.Data);
    if (!Written)
    {
        fprintf(stderr, "AssetBuilder: cannot write '%s'\n", Path);
        return 1;
    }

    DebugLog("AssetBuilder: '%s' written\n", Path);
    return 0;
}
