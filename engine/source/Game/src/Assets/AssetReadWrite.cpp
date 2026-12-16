#pragma once

struct asset_pack
{
    uint8            *Data;
    uint32            Size;
    asset_descriptor *Entries;
    uint32            Count;
};

internal asset_pack ReadEngaFromMemory(void *Data, uint32 Size)
{
    asset_pack Pack = {};

    Assert(Data && Size >= sizeof(asset_file_header));

    asset_file_header *Header = (asset_file_header *)Data;

    uint64 TableEnd = (uint64)Header->AssetTableOffset + (uint64)Header->AssetCount * sizeof(asset_descriptor);
    Assert(Header->Magic == ENGA_MAGIC && Header->Version == ENGA_VERSION && TableEnd <= Size);

    Pack.Data    = (uint8 *)Data;
    Pack.Size    = Size;
    Pack.Entries = (asset_descriptor *)((uint8 *)Data + Header->AssetTableOffset);
    Pack.Count   = Header->AssetCount;

    return Pack;
}

internal void *AssetPackData(asset_pack *Pack, asset_descriptor *Entry)
{
    if (Entry->Offset > Pack->Size || Entry->Size > Pack->Size - Entry->Offset)
    {
        return 0;
    }

    return Pack->Data + Entry->Offset;
}

internal void *CopyAssetData(memory_arena *Arena, void *Data, memory_size Size)
{
    void *Result = PushSize(Arena, Size);
    CopySize(Size, Data, Result);
    return Result;
}

internal void LoadAssetsFromEngaMemory(asset_store *Store, memory_arena *Arena, void *AssetsData, uint32 AssetsSize)
{
    ZeroStruct(*Store);
    asset_pack Assets = ReadEngaFromMemory(AssetsData, AssetsSize);

    for (uint32 Index = 0; Index < Assets.Count; ++Index)
    {
        asset_descriptor *Entry = &Assets.Entries[Index];
        switch ((asset_type)Entry->Type)
        {
            case Asset_Mesh:      ++Store->MeshCount;      break;
            case Asset_Skeleton:  ++Store->SkeletonCount;  break;
            case Asset_Animation: ++Store->AnimationCount; break;
            case Asset_Image:
            {
                if (Entry->Image.Layers == 6) ++Store->CubemapCount;
                else                         ++Store->TextureCount;
            } break;
        }
    }

    Store->Meshes     = PushArrayAligned(Arena, Store->MeshCount, loaded_mesh, alignof(loaded_mesh));
    Store->Textures   = PushArrayAligned(Arena, Store->TextureCount, loaded_image, alignof(loaded_image));
    Store->Cubemaps   = PushArrayAligned(Arena, Store->CubemapCount, loaded_image, alignof(loaded_image));
    Store->Skeletons  = PushArrayAligned(Arena, Store->SkeletonCount, loaded_skeleton, alignof(loaded_skeleton));
    Store->Animations = PushArrayAligned(Arena, Store->AnimationCount, loaded_animation, alignof(loaded_animation));
    Store->MeshCount = Store->TextureCount = Store->CubemapCount = Store->SkeletonCount = Store->AnimationCount = 0;

    for (uint32 Index = 0; Index < Assets.Count; ++Index)
    {
        asset_descriptor *Entry = &Assets.Entries[Index];
        void *Data = AssetPackData(&Assets, Entry);
        Assert(Data);
        if (!Data)
        {
            continue;
        }

        switch ((asset_type)Entry->Type)
        {
            case Asset_Mesh:
            {
                Assert(Entry->Mesh.VertexCount && Entry->Mesh.IndexCount);
                memory_size ByteSize = AssetMeshBytes(Entry->Mesh);
                Assert(ByteSize <= Entry->Size);
                if (ByteSize > Entry->Size)
                {
                    break;
                }

                loaded_mesh *Mesh = &Store->Meshes[Store->MeshCount++];
                *Mesh = {};
                AppendString(Mesh->Name, sizeof(Mesh->Name), 0, Entry->Name);
                Mesh->VertexCount = Entry->Mesh.VertexCount;
                Mesh->IndexCount  = Entry->Mesh.IndexCount;

                uint8 *Bytes = (uint8 *)CopyAssetData(Arena, Data, ByteSize);
                Mesh->Vertices = (enga_vertex *)Bytes;
                Mesh->Indices  = (uint32 *)(Bytes + (memory_size)Mesh->VertexCount * sizeof(enga_vertex));
                Mesh->BindingCount = Entry->Mesh.BindingCount;
                if (Mesh->BindingCount)
                {
                    Mesh->SkinVertices = (enga_skin_vertex *)(Mesh->Indices + Mesh->IndexCount);
                    Mesh->Bindings     = (enga_bone_binding *)(Mesh->SkinVertices + Mesh->VertexCount);
                    AppendString(Mesh->Skeleton, sizeof(Mesh->Skeleton), 0, Entry->Mesh.Skeleton);
                }

                Mesh->BoundsMin = Vector3( REAL32_LARGE,  REAL32_LARGE,  REAL32_LARGE);
                Mesh->BoundsMax = Vector3(-REAL32_LARGE, -REAL32_LARGE, -REAL32_LARGE);
                for (uint32 VertexIndex = 0; VertexIndex < Mesh->VertexCount; ++VertexIndex)
                {
                    Vector3 P = EngaVertexPosition(&Mesh->Vertices[VertexIndex]);
                    for (int Axis = 0; Axis < 3; ++Axis)
                    {
                        Mesh->BoundsMin.Elements[Axis] = Minimum(Mesh->BoundsMin.Elements[Axis], P.Elements[Axis]);
                        Mesh->BoundsMax.Elements[Axis] = Maximum(Mesh->BoundsMax.Elements[Axis], P.Elements[Axis]);
                    }
                }
            } break;

            case Asset_Image:
            {
                bool32 IsCubemap = Entry->Image.Layers == 6;
                uint32 Height = IsCubemap ? Entry->Image.Width : Entry->Image.Height;
                image_format Format = (image_format)Entry->Image.Format;
                memory_size ByteSize = (memory_size)Entry->Image.Width * Height * (IsCubemap ? 6u : 1u) * ImageFormatBytes(Format);
                Assert(ByteSize <= Entry->Size);
                if (ByteSize > Entry->Size) break;

                loaded_image *Image = IsCubemap ? &Store->Cubemaps[Store->CubemapCount++] : &Store->Textures[Store->TextureCount++];
                *Image = {};
                AppendString(Image->Name, sizeof(Image->Name), 0, Entry->Name);
                Image->Pixels = CopyAssetData(Arena, Data, ByteSize);
                Image->Width  = Entry->Image.Width;
                Image->Height = Height;
                Image->SRGB   = Entry->Image.IsSRGB;
                Image->Format = Format;
            } break;

            case Asset_Skeleton:
            {
                memory_size ByteSize = (memory_size)Entry->Skeleton.BoneCount * sizeof(enga_bone);
                Assert(ByteSize <= Entry->Size);
                if (ByteSize > Entry->Size) break;

                loaded_skeleton *Skeleton = &Store->Skeletons[Store->SkeletonCount++];
                *Skeleton = {};
                AppendString(Skeleton->Name, sizeof(Skeleton->Name), 0, Entry->Name);
                Skeleton->BoneCount = Entry->Skeleton.BoneCount;
                Skeleton->Bones     = PushArray(Arena, Skeleton->BoneCount, loaded_bone);

                enga_bone *Source = (enga_bone *)Data;
                for (uint32 BoneIndex = 0; BoneIndex < Skeleton->BoneCount; ++BoneIndex)
                {
                    loaded_bone *Bone = &Skeleton->Bones[BoneIndex];
                    AppendString(Bone->Name, sizeof(Bone->Name), 0, Source[BoneIndex].Name);
                    Bone->Parent = Source[BoneIndex].Parent;
                    Assert(Bone->Parent == ENGA_JOINT_NONE || Bone->Parent < BoneIndex);
                }
            } break;

            case Asset_Animation:
            {
                memory_size ByteSize = AssetAnimationBytes(Entry->Animation);
                Assert(ByteSize <= Entry->Size);
                if (ByteSize > Entry->Size) break;

                loaded_animation *Animation = &Store->Animations[Store->AnimationCount++];
                *Animation = {};
                AppendString(Animation->Name, sizeof(Animation->Name), 0, Entry->Name);
                AppendString(Animation->Skeleton, sizeof(Animation->Skeleton), 0, Entry->Animation.Skeleton);
                Animation->BoneCount       = Entry->Animation.BoneCount;
                Animation->FrameCount      = Entry->Animation.FrameCount;
                Animation->FramesPerSecond = Entry->Animation.FramesPerSecond;
                Animation->Frames          = (transform *)CopyAssetData(Arena, Data, ByteSize);
            } break;

            default:
            {
            } break;
        }
    }

    for (uint32 Index = 0; Index < Store->MeshCount; ++Index)
    {
        loaded_mesh *Mesh = &Store->Meshes[Index];
        if (!Mesh->BindingCount)
        {
            continue;
        }

        Mesh->SkeletonHandle = GetAssetSkeletonHandle(Store, Mesh->Skeleton);
        loaded_skeleton *Skeleton = &Store->Skeletons[Mesh->SkeletonHandle];

        Mesh->BindingBones = PushArray(Arena, Mesh->BindingCount, uint32);
        for (uint32 Binding = 0; Binding < Mesh->BindingCount; ++Binding)
        {
            Mesh->BindingBones[Binding] = AssetHandleByName(Skeleton->Bones, Skeleton->BoneCount, Mesh->Bindings[Binding].BoneName);
            Assert(Mesh->BindingBones[Binding] != ASSET_HANDLE_NONE);
        }
    }

    for (uint32 Index = 0; Index < Store->AnimationCount; ++Index)
    {
        loaded_animation *Animation = &Store->Animations[Index];
        Animation->SkeletonHandle = GetAssetSkeletonHandle(Store, Animation->Skeleton);
        Assert(Animation->BoneCount == Store->Skeletons[Animation->SkeletonHandle].BoneCount);
    }
}
