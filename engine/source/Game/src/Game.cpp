#include "Types.h"
#include "Intrinsics.h"
#include "EngineMath.h"
#include "Memory.h"
#include "PlatformAPI.h"

#include "AssetStore.cpp"
#include "Entity.cpp"
#include "EntityStorage.cpp"
#include "GameInput.cpp"
#include "Camera.cpp"
#include "Collider.cpp"
#include "Material.cpp"
#include "Text.cpp"
#include "UI.cpp"
#include "TimeRewind.cpp"

struct game_state
{
    memory_arena WorldArena;
    memory_arena FrameArena;
    memory_arena AssetArena;

    materials     *Materials;
    uint32         EntityMaterial;
    asset_store    Assets;
    entity_storage Storage;

    camera Camera;
    game_input Controls;

    uint32 Hero;
    TimeLoop Loop;
};

#define FRAME_ARENA_SIZE      Megabytes(24)
#define ASSET_ARENA_SIZE      Megabytes(72)

#include "AssetImport.cpp"
#include "SaveLoad/Parser.cpp"
#include "SaveLoad/SaveLoad.cpp"
#include "DebugEditor.cpp"

internal void AnimateEntities(entity_storage *Storage, real32 dt)
{
    for (uint32 Index = 1; Index < Storage->Count; ++Index)
    {
        Storage->Entities[Index].AnimationTime += dt;
    }
}

internal void PushEntitiesToRender(entity_storage *Storage, asset_store *Assets, memory_arena *FrameArena, render_commands *Commands, entity_highlight Highlight)
{
    for (uint32 Index = 1; Index < Storage->Count; ++Index)
    {
        entity *Entity = &Storage->Entities[Index];

        if (!(Entity->Flags & EntityFlag_Visible))
        {
            continue;
        }

        material_params Params = Entity->MaterialParams;
        if (Entity->StorageIndex == Highlight.StorageIndex)
        {
            Params.Color = Vector4(Highlight.Color.X, Highlight.Color.Y, Highlight.Color.Z, Params.Color.W);
        }

        enga_vertex *PosedVertices = 0;
        if (Entity->AnimationHandle != ASSET_HANDLE_NONE)
        {
            PosedVertices = AssetPoseMesh(Assets, FrameArena, Entity->MeshHandle, Entity->AnimationHandle, Entity->IdleAnimationHandle, Entity->AnimationTime, Entity->IdleWeight);
        }

        PushRenderPosedMesh(Commands, Mat4FromTransform(Entity->Transform), Entity->MeshHandle, Params, PosedVertices);
    }
}

internal entity *AddProp(game_state *GameState, const char *Name, uint32 Mesh, Vector3 Position, Vector3 Scale, Vector3 Color, real32 YawDegrees = 0.0f)
{
    entity *Prop = AddEntity(&GameState->Storage, Entity_Prop);
    Prop->Transform             = TransformAt(Position);
    Prop->Transform.Scale       = Scale;
    Prop->Transform.Orientation = QuatFromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), DegToRad(YawDegrees));
    Prop->MeshHandle            = Mesh;
    Prop->MaterialParams        = MatParams(GameState->EntityMaterial, 0, 0, Vector4(Color.X, Color.Y, Color.Z, 1.0f));
    AppendString(Prop->Name, ENTITY_MAX_NAME, 0, Name);

    return Prop;
}

internal void BuildTestScene(game_state *GameState)
{
    asset_store *Assets = &GameState->Assets;

    uint32 Cube   = GetAssetMeshHandle(Assets, "cube");
    uint32 Sphere = GetAssetMeshHandle(Assets, "sphere");
    uint32 Column = GetAssetMeshHandle(Assets, "RiggedColumn");

    Vector3 White  = Vector3(0.80f, 0.80f, 0.78f);
    Vector3 Red    = Vector3(0.80f, 0.08f, 0.06f);
    Vector3 Green  = Vector3(0.10f, 0.65f, 0.12f);
    Vector3 Blue   = Vector3(0.10f, 0.25f, 0.80f);
    Vector3 Yellow = Vector3(0.85f, 0.65f, 0.08f);
    Vector3 Orange = Vector3(0.90f, 0.35f, 0.05f);
    Vector3 Gray   = Vector3(0.45f, 0.45f, 0.48f);

    entity *Floor = AddProp(GameState, "floor", Cube, Vector3(0.0f, -0.15f, 0.0f), Vector3(12.0f, 0.3f, 12.0f), White);
    Floor->Type = Entity_Floor;

    AddProp(GameState, "wall left",  Cube, Vector3(-5.8f, 2.0f,  0.0f), Vector3( 0.4f, 4.0f, 12.0f), Red);
    AddProp(GameState, "wall right", Cube, Vector3( 5.8f, 2.0f,  0.0f), Vector3( 0.4f, 4.0f, 12.0f), Green);
    AddProp(GameState, "wall back",  Cube, Vector3( 0.0f, 2.0f, -5.8f), Vector3(11.2f, 4.0f,  0.4f), White);
    AddProp(GameState, "roof",       Cube, Vector3( 0.0f, 4.2f, -4.0f), Vector3(12.0f, 0.4f,  4.0f), White);

    AddProp(GameState, "pillar left",  Cube, Vector3(-3.0f, 2.0f, -2.4f), Vector3(0.5f, 4.0f, 0.5f), White);
    AddProp(GameState, "pillar right", Cube, Vector3( 3.0f, 2.0f, -2.4f), Vector3(0.5f, 4.0f, 0.5f), White);

    AddProp(GameState, "tall box",   Cube, Vector3(-3.6f, 1.0f, -4.2f), Vector3(1.0f, 2.0f, 1.0f), White, 20.0f);
    AddProp(GameState, "yellow box", Cube, Vector3( 3.7f, 0.5f, -4.0f), Vector3(1.0f, 1.0f, 1.0f), Yellow, -25.0f);
    AddProp(GameState, "blue box",   Cube, Vector3(-3.8f, 0.6f,  1.4f), Vector3(1.2f, 1.2f, 1.2f), Blue, 35.0f);
    AddProp(GameState, "low box",    Cube, Vector3( 0.6f, 0.3f,  2.6f), Vector3(1.6f, 0.6f, 0.8f), Gray, 10.0f);

    AddProp(GameState, "white ball",  Sphere, Vector3(-1.2f, 0.8f, -1.0f), Vector3(1.6f, 1.6f, 1.6f), White);
    AddProp(GameState, "orange ball", Sphere, Vector3(-1.9f, 0.4f,  1.8f), Vector3(0.8f, 0.8f, 0.8f), Orange);
    AddProp(GameState, "egg",         Sphere, Vector3( 4.2f, 0.7f, -1.2f), Vector3(0.9f, 1.4f, 0.9f), White);

    for (uint32 Step = 0; Step < 4; ++Step)
    {
        real32 Height = 0.3f * (real32)(Step + 1);
        AddProp(GameState, "stair", Cube, Vector3(4.6f, 0.5f * Height, 4.2f - 0.6f * (real32)Step), Vector3(1.8f, Height, 0.6f), Gray);
    }

    entity *Lamp = AddProp(GameState, "lamp", Sphere, Vector3(0.6f, 1.2f, -4.2f), Vector3(0.7f, 0.7f, 0.7f), Vector3(1.0f, 0.55f, 0.2f));
    Lamp->MaterialParams.Emission = 6.0f;

    entity *Bending = AddProp(GameState, "bending column", Column, Vector3(-0.8f, 0.0f, 3.8f), Vector3(1.0f, 1.0f, 1.0f), Green);
    Bending->AnimationHandle = GetAssetAnimationHandle(Assets, "RiggedColumnBend");
}

internal void BuildHero(game_state* GameState)
{
    asset_store* Assets = &GameState->Assets;
    materials* Materials = GameState->Materials;

    uint32 TestTextureHandle = GetAssetTextureHandle(Assets, "TestTexture");
    uint32 TextureHandles[] = { TestTextureHandle };

    uint32 TestMale = GetAssetMeshHandle(Assets, "TestMale");

    uint32 PropMaterial = LitMaterial(Materials);
    material_params Params = MatParams(PropMaterial, TextureHandles, 1, Vector4(1, 1, 1, 1));

    entity *Hero = AddEntity(&GameState->Storage, Entity_Prop);
    Hero->Transform           = TransformAt(Vector3(2.5f, 0.0f, 0.0f));
    Hero->MeshHandle          = TestMale;
    Hero->MaterialParams      = Params;
    Hero->AnimationHandle     = GetAssetAnimationHandle(Assets, "TestMaleRun");
    Hero->IdleAnimationHandle = GetAssetAnimationHandle(Assets, "TestMaleIdle");
    Hero->IdleWeight          = 1.0f;

    GameState->Hero = Hero->StorageIndex;
}

internal void UpdateHero(game_state* GameState, game_input* Input)
{
    Vector3 vec = Input->Debug ? Vector3(0, 0, 0) : Vector3(Input->MoveAxis.X, 0, -Input->MoveAxis.Z);
    if (LengthSq(vec) > 1.0f) vec = Normalize(vec);

    entity *player = GetEntity(&GameState->Storage, GameState->Hero);
    player->Transform.Position += vec * Input->Time.Delta * 4;

    real32 Blend = IDLE_BLEND_SPEED * Input->Time.Delta;
    if (LengthSq(vec) > 0.0f)
    {
        real32 Angle = ATan2(vec.X, vec.Z);
        Quaternion Target = QuatFromAxisAngle(Vector3(0, 1, 0), Angle);
        real32 T = Clamp01(10.0f * Input->Time.Delta);
        player->Transform.Orientation = QuatNLerp(player->Transform.Orientation, Target, T);
        Blend = -Blend;
    }
    player->IdleWeight = Clamp01(player->IdleWeight + Blend);
}

internal void UpdateENV(game_state* GameState, render_commands* RenderCommands)
{
    directional_light DirLight = {};
    DirLight.Color = Vector4(1, 1, 1, 1);
    DirLight.Direction = Vector3(0.4f, 1.0f, 0.3f);
    DirLight.Intensity = 4.0f;

    Vector3 SkyColor = Vector3(0.20f, 0.30f, 0.50f);
    PushBindLight(RenderCommands, DirLight, SkyColor);
}

internal void InitGame(game_memory *Memory, game_state *GameState, render_commands *RenderCommands)
{
    InitializeArena(&GameState->WorldArena, Memory->PermanentStorageSize - sizeof(game_state), (uint8 *)Memory->PermanentStorage + sizeof(game_state));

    memory_arena *WorldArena = &GameState->WorldArena;
    SubArena(&GameState->FrameArena, WorldArena, FRAME_ARENA_SIZE);
    SubArena(&GameState->AssetArena, WorldArena, ASSET_ARENA_SIZE);

    LoadAssetsFromEnga(Memory, GameState, RenderCommands);

    GameState->Materials = PushStruct(WorldArena, materials);

    InitMaterials(GameState->Materials);
    GameState->EntityMaterial = LitMaterial(GameState->Materials);

    EntityStorageInit(&GameState->Storage);
    LoadPrefabs(Memory);
    LoadEntites(Memory);

#if ENGINE_INTERNAL
    InitDebugEditor(Memory, GameState);
#endif
    InitCamera(&GameState->Camera, Vector3(0.0f, 4.0f, 4.0f), Vector3(-45.0f, 0.0f, 0.0f), DegToRad(75.0f));
    
    BuildTestScene(GameState);
    BuildHero(GameState);
    TakeSnapshot(&GameState->Storage, &GameState->Loop);
    PushMaterialsToRender(GameState->Materials, RenderCommands);
}

extern "C" __declspec(dllexport)
GAME_UPDATE_AND_RENDER(GameUpdateAndRender)
{
    Assert(sizeof(game_state) <= Memory->PermanentStorageSize);
    game_state *GameState = (game_state *)Memory->PermanentStorage;

    if (!Memory->IsInitialized)
    {
        InitGame(Memory, GameState, RenderCommands);
        Memory->IsInitialized = true;
    }

    ResetArena(&GameState->FrameArena);

    camera        *Camera   = &GameState->Camera;
    game_input    *Controls = &GameState->Controls;

    BindInput(Controls, Input);

    if (Input->Keys['R'].EndedDown && Input->Keys['R'].HalfTransitionCount)
    {
        Replay(&GameState->Storage, &GameState->Loop, GameState->Hero);
    }

    UpdateHero(GameState, Controls);
    UpdateCamera(Camera, Controls);

    entity_highlight Highlight = {};
#if ENGINE_INTERNAL
    UpdateDebugEditor(Memory, GameState, RenderCommands, &Highlight);
#endif

    PushBindCamera(RenderCommands, CameraView(Camera), Camera->Position, Camera->FovY);
    AnimateEntities(&GameState->Storage, Controls->Time.Delta);
    Record(GetEntity(&GameState->Storage, GameState->Hero), &GameState->Loop, &Controls->Time);
    PlayGhosts(&GameState->Storage, &GameState->Loop);

    PushEntitiesToRender(&GameState->Storage, &GameState->Assets, &GameState->FrameArena, RenderCommands, Highlight);

    UpdateENV(GameState, RenderCommands);
}

extern "C" __declspec(dllexport)
GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
}
