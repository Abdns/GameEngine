#pragma once

enum anim_set
{
    AnimSet_None,
    AnimSet_Male,
    AnimSet_Count,
};

struct character_anims
{
    uint32 Idle;
    uint32 Run;
};

struct animations
{
    uint32 MaleIdle;
    uint32 MaleRun;
    uint32 ColumnBend;

    character_anims Sets[AnimSet_Count];
};

internal void InitAnimations(animations *Animations, asset_store *Store)
{
    Animations->MaleIdle   = GetAssetAnimationHandle(Store, "TestMaleIdle");
    Animations->MaleRun    = GetAssetAnimationHandle(Store, "TestMaleRun");
    Animations->ColumnBend = GetAssetAnimationHandle(Store, "RiggedColumnBend");

    character_anims *Male = &Animations->Sets[AnimSet_Male];
    Male->Idle = Animations->MaleIdle;
    Male->Run  = Animations->MaleRun;
}

internal void SampleAnimation(loaded_animation *Animation, real32 Time, transform *LocalPose)
{
    real32 Frame  = Time * Animation->FramesPerSecond;
    uint32 FrameA = (uint32)Frame % Animation->FrameCount;
    uint32 FrameB = (FrameA + 1) % Animation->FrameCount;
    real32 T      = Frame - (real32)(uint32)Frame;

    transform *PoseA = &Animation->Frames[FrameA * Animation->BoneCount];
    transform *PoseB = &Animation->Frames[FrameB * Animation->BoneCount];

    for (uint32 BoneIndex = 0; BoneIndex < Animation->BoneCount; ++BoneIndex)
    {
        LocalPose[BoneIndex] = TransformLerp(PoseA[BoneIndex], PoseB[BoneIndex], T);
    }
}

internal void BonesToModelSpace(loaded_skeleton *Skeleton, transform *LocalPose, Matrix4 *ModelSpace)
{
    for (uint32 BoneIndex = 0; BoneIndex < Skeleton->BoneCount; ++BoneIndex)
    {
        uint32  Parent = Skeleton->Bones[BoneIndex].Parent;
        Matrix4 Local  = Mat4FromTransform(LocalPose[BoneIndex]);

        ModelSpace[BoneIndex] = (Parent == ENGA_JOINT_NONE) ? Local : Mat4Multiply(ModelSpace[Parent], Local);
    }
}

internal enga_vertex *AssetPoseMesh(asset_store *Store, memory_arena *Arena, uint32 MeshHandle, uint32 AnimationHandle, uint32 IdleHandle, real32 Time, real32 IdleWeight)
{
    loaded_mesh      *Mesh      = &Store->Meshes[MeshHandle];
    loaded_animation *Animation = &Store->Animations[AnimationHandle];
    Assert(Mesh->Skin.SkeletonHandle == Animation->SkeletonHandle);

    loaded_skeleton *Skeleton = &Store->Skeletons[Mesh->Skin.SkeletonHandle];

    transform *LocalPose = PushArray(Arena, Skeleton->BoneCount, transform);
    Matrix4   *ModelSpace = PushArray(Arena, Skeleton->BoneCount, Matrix4);
    SampleAnimation(Animation, Time, LocalPose);
    if (IdleWeight > 0.0f)
    {
        loaded_animation *Idle = &Store->Animations[IdleHandle];
        Assert(Idle->SkeletonHandle == Animation->SkeletonHandle);

        transform *IdlePose = PushArray(Arena, Skeleton->BoneCount, transform);
        SampleAnimation(Idle, Time, IdlePose);
        for (uint32 BoneIndex = 0; BoneIndex < Skeleton->BoneCount; ++BoneIndex)
        {
            LocalPose[BoneIndex] = TransformLerp(LocalPose[BoneIndex], IdlePose[BoneIndex], IdleWeight);
        }
    }
    BonesToModelSpace(Skeleton, LocalPose, ModelSpace);

    Matrix4 *Skin = PushArray(Arena, Mesh->Skin.BindPoseCount, Matrix4);
    for (uint32 BindIndex = 0; BindIndex < Mesh->Skin.BindPoseCount; ++BindIndex)
    {
        Skin[BindIndex] = Mat4Multiply(ModelSpace[Mesh->Skin.BindPoseBones[BindIndex]], Mesh->Skin.BindPose[BindIndex].InverseBind);
    }

    enga_vertex *Result = PushArray(Arena, Mesh->VertexCount, enga_vertex);
    for (uint32 VertexIndex = 0; VertexIndex < Mesh->VertexCount; ++VertexIndex)
    {
        enga_vertex      *Source  = &Mesh->Vertices[VertexIndex];
        enga_skin_vertex *Weights = &Mesh->Skin.VertexWeights[VertexIndex];

        Vector3 Position = Vector3(Source->Pos[0], Source->Pos[1], Source->Pos[2]);
        Vector3 Normal   = Vector3(Source->Normal[0], Source->Normal[1], Source->Normal[2]);

        Vector3 PosedPosition = Vector3(0.0f, 0.0f, 0.0f);
        Vector3 PosedNormal   = Vector3(0.0f, 0.0f, 0.0f);
        for (uint32 Influence = 0; Influence < ENGA_MAX_SKIN_INFLUENCES; ++Influence)
        {
            real32   Weight = Weights->Weights[Influence];
            Matrix4 *Matrix = &Skin[Weights->Joints[Influence]];

            PosedPosition += Weight * Mat4Transform(*Matrix, Position, 1.0f);
            PosedNormal   += Weight * Mat4Transform(*Matrix, Normal, 0.0f);
        }
        PosedNormal = Normalize(PosedNormal);

        enga_vertex *Posed = &Result[VertexIndex];
        *Posed = *Source;
        Posed->Pos[0]    = PosedPosition.X;
        Posed->Pos[1]    = PosedPosition.Y;
        Posed->Pos[2]    = PosedPosition.Z;
        Posed->Normal[0] = PosedNormal.X;
        Posed->Normal[1] = PosedNormal.Y;
        Posed->Normal[2] = PosedNormal.Z;
    }

    return Result;
}
