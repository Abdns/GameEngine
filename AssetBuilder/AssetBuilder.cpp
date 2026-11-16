#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "Types.h"
#include "Strings.h"
#include "EngaFormat.h"
#include "ImportChecks.h"
#include "Loaders/GLB.h"
#include "Loaders/TGA.h"
#include "Loaders/HDR.h"
#include "Loaders/Cubemap.h"

#define MAX_PACK_ASSETS 64

struct enga_asset_table
{
    asset_descriptor Entries[MAX_PACK_ASSETS];
    void       *Data[MAX_PACK_ASSETS];
    uint32      Count;
};

struct asset_source
{
    asset_type  Type;
    const char *Name;
    void       *Data;
    union
    {
        asset_mesh_info      Mesh;
        asset_image_info     Image;
        asset_skeleton_info  Skeleton;
        asset_animation_info Animation;
    };
};

struct asset_file_buffer
{
    file_data File;
    ~asset_file_buffer() { Win32FreeFileMemory(File.Data); }
};

internal file_data ReadAssetFile(const char *Path)
{
    file_data Result = Win32ReadEntireFile(Path);
    if (!Result.Data)
    {
        fprintf(stderr, "AssetBuilder: cannot read '%s'\n", Path);
        RequireAsset(Result.Data);
    }

    return Result;
}

internal void AddAsset(enga_asset_table *Table, asset_source Source)
{
    RequireAsset(Table->Count < MAX_PACK_ASSETS);
    RequireAsset(Source.Name);
    RequireAsset(Source.Data);

    asset_descriptor *Entry = &Table->Entries[Table->Count];
    *Entry = {};
    Entry->Type = (uint32)Source.Type;
    AppendString(Entry->Name, ENGA_MAX_ASSET_NAME, 0, Source.Name);

    switch (Source.Type)
    {
        case Asset_Mesh:
        {
            RequireAsset(Source.Mesh.VertexCount);

            Entry->Mesh = Source.Mesh;
            Entry->Size = AssetMeshBytes(Source.Mesh);
        } break;

        case Asset_Skeleton:
        {
            RequireAsset(Source.Skeleton.BoneCount);

            Entry->Skeleton = Source.Skeleton;
            Entry->Size     = (uint64)Source.Skeleton.BoneCount * sizeof(enga_bone);
        } break;

        case Asset_Animation:
        {
            RequireAsset(Source.Animation.BoneCount && Source.Animation.FrameCount);

            Entry->Animation = Source.Animation;
            Entry->Size      = AssetAnimationBytes(Source.Animation);
        } break;

        case Asset_Image:
        {
            RequireAsset(Source.Image.Width && Source.Image.Height && Source.Image.Layers);

            Entry->Image = Source.Image;
            Entry->Size  = (uint64)Source.Image.Width * Source.Image.Height * Source.Image.Layers *
                           ImageFormatBytes((image_format)Source.Image.Format);
        } break;

        default:
        {
            RequireAsset(!"unsupported asset type");
        } break;
    }

    Table->Data[Table->Count] = Source.Data;
    Table->Count++;
}

internal void LoadSkyCubemap(enga_asset_table *Table, memory_arena *Arena, const char *Path, const char *Name, uint32 FaceSize)
{
    asset_file_buffer Source = { ReadAssetFile(Path) };

    loaded_hdr Equirect = ParseHDR(Arena, Source.File.Data, Source.File.Size);
    RequireAsset(Equirect.Pixels);

    loaded_cubemap Cube = EquirectToCubemap(Arena, &Equirect, FaceSize);
    RequireAsset(Cube.Pixels);

    asset_source Cubemap = {};
    Cubemap.Type         = Asset_Image;
    Cubemap.Name         = Name;
    Cubemap.Data         = Cube.Pixels;
    Cubemap.Image.Format = ImageFormat_RGBA16F;
    Cubemap.Image.Width  = Cube.FaceSize;
    Cubemap.Image.Height = Cube.FaceSize;
    Cubemap.Image.Layers = 6;
    AddAsset(Table, Cubemap);
}

internal void LoadTexture(enga_asset_table *Table, memory_arena *Arena, const char *Path, const char *Name)
{
    asset_file_buffer Source = { ReadAssetFile(Path) };
    loaded_bitmap Bitmap = ParseTGA(Arena, Source.File.Data, Source.File.Size);
    RequireAsset(Bitmap.Pixels);

    asset_source Texture = {};
    Texture.Type         = Asset_Image;
    Texture.Name         = Name;
    Texture.Data         = Bitmap.Pixels;
    Texture.Image.Format = ImageFormat_RGBA8;
    Texture.Image.IsSRGB = true;
    Texture.Image.Width  = Bitmap.Width;
    Texture.Image.Height = Bitmap.Height;
    Texture.Image.Layers = 1;
    AddAsset(Table, Texture);
}

internal const char *ImageExtension(const char *Name)
{
    const char *Extension = "";
    for (const char *At = Name; *At; ++At)
    {
        if (*At == '.') Extension = At;
    }
    return Extension;
}

internal bool32 LoadImages(enga_asset_table *Table, memory_arena *Arena, const char *Directory)
{
    char SearchPath[512];
    uint32 DirectoryLength = (uint32)lstrlenA(Directory);
    if (DirectoryLength + 3 > ArrayCount(SearchPath))
    {
        DebugLog("AssetBuilder: image directory path is too long\n");
        return false;
    }
    uint32 At = AppendString(SearchPath, ArrayCount(SearchPath), 0, Directory);
    AppendString(SearchPath, ArrayCount(SearchPath), At, "\\*");

    WIN32_FIND_DATAA Found;
    HANDLE Search = FindFirstFileA(SearchPath, &Found);
    if (Search == INVALID_HANDLE_VALUE)
    {
        DWORD Error = GetLastError();
        if (Error == ERROR_FILE_NOT_FOUND) return true;
        DebugLog("AssetBuilder: cannot scan '%s' (error %lu)\n", Directory, Error);
        return false;
    }

    char Files[MAX_PACK_ASSETS][MAX_PATH];
    uint32 FileCount = 0;
    do
    {
        if (Found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;

        const char *Extension = ImageExtension(Found.cFileName);
        if (lstrcmpiA(Extension, ".tga") != 0 && lstrcmpiA(Extension, ".hdr") != 0) continue;

        if (FileCount >= MAX_PACK_ASSETS - Table->Count)
        {
            DebugLog("AssetBuilder: too many images in '%s' (pack limit is %u assets)\n", Directory, MAX_PACK_ASSETS);
            FindClose(Search);
            return false;
        }
        AppendString(Files[FileCount++], MAX_PATH, 0, Found.cFileName);
    } while (FindNextFileA(Search, &Found));

    DWORD SearchError = GetLastError();
    FindClose(Search);
    if (SearchError != ERROR_NO_MORE_FILES)
    {
        DebugLog("AssetBuilder: cannot finish scanning '%s' (error %lu)\n", Directory, SearchError);
        return false;
    }

    // Directory enumeration order is unspecified; keep pack ordering reproducible.
    for (uint32 Index = 1; Index < FileCount; ++Index)
    {
        char FileName[MAX_PATH];
        AppendString(FileName, MAX_PATH, 0, Files[Index]);
        uint32 Insert = Index;
        while (Insert > 0 && lstrcmpA(Files[Insert - 1], FileName) > 0)
        {
            AppendString(Files[Insert], MAX_PATH, 0, Files[Insert - 1]);
            --Insert;
        }
        AppendString(Files[Insert], MAX_PATH, 0, FileName);
    }

    for (uint32 Index = 0; Index < FileCount; ++Index)
    {
        const char *FileName = Files[Index];
        const char *Extension = ImageExtension(FileName);
        uint32 NameLength = (uint32)(Extension - FileName);
        if (!NameLength || NameLength >= ENGA_MAX_ASSET_NAME)
        {
            DebugLog("AssetBuilder: image name '%s' must contain 1 to %u bytes before the extension\n", FileName, ENGA_MAX_ASSET_NAME - 1);
            return false;
        }

        char Name[ENGA_MAX_ASSET_NAME];
        CopySize(NameLength, (void *)FileName, Name);
        Name[NameLength] = 0;
        for (uint32 AssetIndex = 0; AssetIndex < Table->Count; ++AssetIndex)
        {
            asset_descriptor *Entry = &Table->Entries[AssetIndex];
            if (Entry->Type == Asset_Image && StringsAreEqual(Entry->Name, Name))
            {
                DebugLog("AssetBuilder: duplicate image name '%s'\n", Name);
                return false;
            }
        }

        char Path[512];
        if (DirectoryLength + 1 + (uint32)lstrlenA(FileName) + 1 > ArrayCount(Path))
        {
            DebugLog("AssetBuilder: path to image '%s' is too long\n", FileName);
            return false;
        }
        At = AppendString(Path, ArrayCount(Path), 0, Directory);
        At = AppendString(Path, ArrayCount(Path), At, "\\");
        AppendString(Path, ArrayCount(Path), At, FileName);

        if (lstrcmpiA(Extension, ".tga") == 0)
        {
            LoadTexture(Table, Arena, Path, Name);
        }
        else
        {
            // HDR files in this directory are equirectangular environment maps.
            LoadSkyCubemap(Table, Arena, Path, Name, 512);
        }
        DebugLog("AssetBuilder: image '%s' loaded from '%s'\n", Name, Path);
    }
    return true;
}

internal void LoadGLB(enga_asset_table *Table, memory_arena *Arena, const char *Path)
{
    asset_file_buffer Source = { ReadAssetFile(Path) };

    glb_file Glb = ParseGLB(Arena, Source.File.Data, Source.File.Size);
    RequireAsset(Glb.Root);

    json_token *Nodes = JsonGet(Glb.Root, "nodes");
    json_token *Skins = JsonGet(Glb.Root, "skins");

    uint32 SkeletonCount = Skins ? Skins->Count : 0;
    glb_skeleton *Skeletons = SkeletonCount ? PushAssetArray<glb_skeleton>(Arena, SkeletonCount) : 0;
    for (uint32 SkinIndex = 0; SkinIndex < SkeletonCount; ++SkinIndex)
    {
        glb_skeleton *Skeleton = &Skeletons[SkinIndex];
        *Skeleton = GLBSkinSkeleton(Arena, &Glb, JsonAt(Skins, SkinIndex));

        asset_source SkeletonAsset = {};
        SkeletonAsset.Type               = Asset_Skeleton;
        SkeletonAsset.Name               = Skeleton->Name;
        SkeletonAsset.Data               = Skeleton->Bones;
        SkeletonAsset.Skeleton.BoneCount = Skeleton->JointCount;
        AddAsset(Table, SkeletonAsset);

        DebugLog("AssetBuilder: skeleton '%s' with %u bones\n", Skeleton->Name, Skeleton->JointCount);
    }

    json_token *Meshes = JsonGet(Glb.Root, "meshes");
    for (uint32 MeshIndex = 0; MeshIndex < (Meshes ? Meshes->Count : 0); ++MeshIndex)
    {
        json_token *Mesh = JsonAt(Meshes, MeshIndex);

        char *Name = JsonCString(JsonGet(Mesh, "name"));
        RequireAsset(Name);

        glb_skeleton *Skeleton = 0;
        for (uint32 NodeIndex = 0; NodeIndex < (Nodes ? Nodes->Count : 0); ++NodeIndex)
        {
            json_token *Node = JsonAt(Nodes, NodeIndex);
            uint32 SkinIndex = JsonU32(JsonGet(Node, "skin"), ENGA_JOINT_NONE);
            if (JsonU32(JsonGet(Node, "mesh"), ENGA_JOINT_NONE) == MeshIndex && SkinIndex < SkeletonCount)
            {
                Skeleton = &Skeletons[SkinIndex];
            }
        }

        glb_geometry Geometry = GLBMeshGeometry(Arena, &Glb, Mesh, Skeleton);
        RequireAsset(Geometry.Blob);

        asset_source MeshAsset = {};
        MeshAsset.Type             = Asset_Mesh;
        MeshAsset.Name             = Name;
        MeshAsset.Data             = Geometry.Blob;
        MeshAsset.Mesh.VertexCount = Geometry.VertexCount;
        MeshAsset.Mesh.IndexCount  = Geometry.IndexCount;
        MeshAsset.Mesh.BindingCount = Geometry.JointCount;
        if (Geometry.JointCount)
        {
            AppendString(MeshAsset.Mesh.Skeleton, ENGA_MAX_ASSET_NAME, 0, Skeleton->Name);
        }
        AddAsset(Table, MeshAsset);
    }

    json_token *Animations = JsonGet(Glb.Root, "animations");
    for (uint32 AnimationIndex = 0; AnimationIndex < (Animations ? Animations->Count : 0); ++AnimationIndex)
    {
        json_token *Animation = JsonAt(Animations, AnimationIndex);

        char *Name = JsonCString(JsonGet(Animation, "name"));
        RequireAsset(Name);

        bool32 Added = false;
        for (uint32 SkinIndex = 0; SkinIndex < SkeletonCount && !Added; ++SkinIndex)
        {
            glb_animation Clip = GLBSampleAnimation(Arena, &Glb, Animation, &Skeletons[SkinIndex]);
            if (!Clip.BonePoses)
            {
                continue;
            }

            asset_source AnimationAsset = {};
            AnimationAsset.Type                      = Asset_Animation;
            AnimationAsset.Name                      = Name;
            AnimationAsset.Data                      = Clip.BonePoses;
            AnimationAsset.Animation.BoneCount       = Skeletons[SkinIndex].JointCount;
            AnimationAsset.Animation.FrameCount      = Clip.FrameCount;
            AnimationAsset.Animation.FramesPerSecond = ENGA_ANIMATION_FPS;
            AppendString(AnimationAsset.Animation.Skeleton, ENGA_MAX_ASSET_NAME, 0, Skeletons[SkinIndex].Name);
            AddAsset(Table, AnimationAsset);
            Added = true;

            DebugLog("AssetBuilder: animation '%s' (%u frames) for skeleton '%s'\n", Name, Clip.FrameCount, Skeletons[SkinIndex].Name);
        }

        if (!Added)
        {
            DebugLog("GLB: animation '%s' does not drive any skeleton, skipped\n", Name);
        }
    }
}

internal file_data CreateENGA(enga_asset_table *Table)
{
    asset_file_header Header = {};
    Header.Magic            = ENGA_MAGIC;
    Header.Version          = ENGA_VERSION;
    Header.AssetCount       = Table->Count;
    Header.AssetTableOffset = (uint32)sizeof(asset_file_header);

    uint64 DataOffset = sizeof(asset_file_header) + (uint64)Table->Count * sizeof(asset_descriptor);
    for (uint32 i = 0; i < Table->Count; ++i)
    {
        Table->Entries[i].Offset = DataOffset;
        DataOffset += Table->Entries[i].Size;
    }

    RequireAsset(DataOffset <= UINT32_MAX);
    uint8 *Bytes = (uint8 *)VirtualAlloc(0, (size_t)DataOffset, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    RequireAsset(Bytes);
    memcpy(Bytes, &Header, sizeof(Header));
    memcpy(Bytes + Header.AssetTableOffset, Table->Entries, Table->Count * sizeof(asset_descriptor));

    for (uint32 i = 0; i < Table->Count; ++i)
    {
        memcpy(Bytes + Table->Entries[i].Offset, Table->Data[i], (size_t)Table->Entries[i].Size);
    }

    return { Bytes, (uint32)DataOffset };
}

internal file_data BuildAssetPack()
{
    try
    {
        uint32 ArenaSize = (uint32)Megabytes(64);
        asset_file_buffer Scratch = { { VirtualAlloc(0, ArenaSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE), ArenaSize } };
        RequireAsset(Scratch.File.Data);

        memory_arena Arena;
        InitializeArena(&Arena, ArenaSize, Scratch.File.Data);
        enga_asset_table Table = {};

        LoadGLB(&Table, &Arena, ENGA_ASSET_DIR "\\models\\TestShapes\\TestShapes.glb");
        LoadGLB(&Table, &Arena, ENGA_ASSET_DIR "\\models\\Gizmo\\Gizmo.glb");
        LoadGLB(&Table, &Arena, ENGA_ASSET_DIR "\\models\\TestShapes\\RiggedColumn.glb");
        LoadGLB(&Table, &Arena, ENGA_ASSET_DIR "\\models\\TestShapes\\TestMale.glb");
        RequireAsset(LoadImages(&Table, &Arena, ENGA_ASSET_DIR "\\images"));
        DebugLog("AssetBuilder: packed %u assets\n", Table.Count);
        return CreateENGA(&Table);
    }
    catch (const char *Error)
    {
        fprintf(stderr, "AssetBuilder: build failed (%s)\n", Error);
        return {};
    }
}
