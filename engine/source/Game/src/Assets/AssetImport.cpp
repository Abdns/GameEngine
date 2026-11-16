#if ENGINE_INTERNAL

template <typename asset>
internal bool32 KeepAssetHandles(asset_pack *Pack, uint32 *Next, const asset *Previous, uint32 Count, asset_type Type, uint32 ImageLayers = 0)
{
    for (uint32 Handle = 0; Handle < Count; ++Handle)
    {
        uint32 Index = *Next;
        for (; Index < Pack->Count; ++Index)
        {
            asset_descriptor *Entry = &Pack->Entries[Index];
            if (Entry->Type == (uint32)Type && (Type != Asset_Image || Entry->Image.Layers == ImageLayers) &&
                StringsAreEqual(Entry->Name, Previous[Handle].Name))
            {
                break;
            }
        }

        if (Index == Pack->Count)
        {
            DebugLog("[assets] '%s' was removed or renamed. Rebuild assets and restart the game.\n", Previous[Handle].Name);
            return false;
        }

        // Move the existing handle ahead of new entries of the same type.
        asset_descriptor Entry = Pack->Entries[Index];
        for (; Index > *Next; --Index)
        {
            Pack->Entries[Index] = Pack->Entries[Index - 1];
        }
        Pack->Entries[(*Next)++] = Entry;
    }
    return true;
}

internal bool32 PrepareAssetReload(asset_pack *Pack, const asset_store *Previous)
{
    uint32 MeshCount = 0;
    uint32 TextureCount = 0;
    uint32 CubemapCount = 0;
    for (uint32 Index = 0; Index < Pack->Count; ++Index)
    {
        asset_descriptor *Entry = &Pack->Entries[Index];
        if (Entry->Type == Asset_Mesh) ++MeshCount;
        if (Entry->Type == Asset_Image)
        {
            if (Entry->Image.Layers == 6) ++CubemapCount;
            else                        ++TextureCount;
        }
    }
    if (MeshCount > CommandCapacity(Load_Mesh) || TextureCount > CommandCapacity(Load_Texture) ||
        CubemapCount > CommandCapacity(Load_Cubemap))
    {
        DebugLog("[assets] The new pack exceeds the renderer's asset limits.\n");
        return false;
    }

    uint32 Next = 0;
    return KeepAssetHandles(Pack, &Next, Previous->Meshes, Previous->MeshCount, Asset_Mesh) &&
           KeepAssetHandles(Pack, &Next, Previous->Textures, Previous->TextureCount, Asset_Image, 1) &&
           KeepAssetHandles(Pack, &Next, Previous->Cubemaps, Previous->CubemapCount, Asset_Image, 6) &&
           KeepAssetHandles(Pack, &Next, Previous->Skeletons, Previous->SkeletonCount, Asset_Skeleton) &&
           KeepAssetHandles(Pack, &Next, Previous->Animations, Previous->AnimationCount, Asset_Animation);
}

internal bool32 RebuildGameAssets(game_memory *Memory, game_state *GameState, render_commands *Commands)
{
    file_data Built = Memory->PlatformBuildAssetPack();
    if (!Built.Data)
    {
        return false;
    }

    asset_pack Pack = ReadEngaFromMemory(Built.Data, Built.Size);
    bool32 Ready = PrepareAssetReload(&Pack, &GameState->Assets);
    if (Ready)
    {
        Ready = Memory->PlatformWriteEntireFile(ENGA_PACK_PATH, Built.Size, Built.Data);
        if (Ready)
        {
            void *OldFile = GameState->Assets.File.Data;
            ResetArena(&GameState->AssetArena);
            LoadAssetsFromEngaMemory(&GameState->Assets, &GameState->AssetArena, Built.Data, Built.Size);
            PushAssetsToRender(&GameState->Assets, Commands);
            Memory->PlatformFreeFileMemory(OldFile);
        }
        else
        {
            DebugLog("[assets] Cannot write '%s'.\n", ENGA_PACK_PATH);
        }
    }

    if (!Ready)
    {
        Memory->PlatformFreeFileMemory(Built.Data);
    }

    return Ready;
}

#endif
