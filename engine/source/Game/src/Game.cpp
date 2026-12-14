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
#include "Gizmo.cpp"

struct game_state
{
    memory_arena WorldArena;
    memory_arena FrameArena;
    memory_arena AssetArena;

    materials     *Materials;
    asset_store    Assets;
    entity_storage Storage;

    camera Camera;
    game_input Controls;

    uint32 Hero;

#if ENGINE_INTERNAL
    uint8 debug;
    uint8 builder;
    ui_context    DebugUI;
    gizmo_context Gizmo;

    int32 AssetImportStatus;
#endif
};

#include "AssetImport.cpp"
#include "DebugEditor.cpp"
#include "SaveLoad/Parser.cpp"
#include "SaveLoad/SaveLoad.cpp"

#define FRAME_ARENA_SIZE      Megabytes(8)
#define ASSET_ARENA_SIZE      Megabytes(72)
#define ENTITY_CAPACITY       4096


internal void AnimateEntities(entity_storage *Storage, asset_store *Assets, real32 dt)
{
    for (uint32 Index = 1; Index < Storage->Count; ++Index)
    {
        entity *Entity = &Storage->Entities[Index];
        if (Entity->AnimationHandle == ASSET_HANDLE_NONE)
        {
            continue;
        }

        real32 Duration = Assets->Animations[Entity->AnimationHandle].Duration;

        Entity->AnimationTime += dt;
        while (Duration > 0.0f && Entity->AnimationTime >= Duration)
        {
            Entity->AnimationTime -= Duration;
        }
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
            PosedVertices = AssetPoseMesh(Assets, FrameArena, Entity->MeshHandle, Entity->AnimationHandle, Entity->AnimationTime);
        }

        PushRenderPosedMesh(Commands, Mat4FromTransform(Entity->Transform), Entity->MeshHandle, Params, PosedVertices);
    }
}

internal void BuildTestScene(game_state *GameState)
{
    asset_store *Assets    = &GameState->Assets;
    materials   *Materials = GameState->Materials;


    uint32 TestTextureHandle = GetAssetTextureHandle(Assets, "TestTexture");
    uint32 TextureHandles[] = { TestTextureHandle };

    uint32 Cube = GetAssetMeshHandle(Assets, "cube");
    uint32 Sphere = GetAssetMeshHandle(Assets, "sphere");
    uint32 Plane = GetAssetMeshHandle(Assets, "plane");

    uint32 PropMaterial = UnlitMaterial(Materials);
    material_params Params = MatParams(PropMaterial, TextureHandles, 1, Vector4(1, 1, 1, 1));

    AddEntity(&GameState->Storage, {Entity_Floor, TransformAt(Vector3(0.0f, -2.1f, 0.0f)), Plane, Params, "floor"});
    AddEntity(&GameState->Storage, {Entity_Prop, TransformAt(Vector3(-2.5f, 0.0f, 0.0f)), Sphere, Params});
    AddEntity(&GameState->Storage, {Entity_Prop, TransformAt(Vector3(2.5f, 0.0f, 0.0f)), Cube, Params});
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

    GameState->Hero = AddEntity(&GameState->Storage, {Entity_Prop, TransformAt(Vector3(2.5f, 0.0f, 0.0f)), TestMale, Params});
}

internal void UpdateHero(game_state* GameState, game_input* Input)
{
    if (!GameState->debug)
    {
        Vector3 vec = Vector3(Input->MoveAxis.X, 0, -Input->MoveAxis.Z);

        entity *player = GetEntity(&GameState->Storage, GameState->Hero);
        player->Transform.Position += vec * Input->dtForFrame * 4;
    }
}

internal void UpdateENV(game_state* GameState, render_commands* RenderCommands)
{
    directional_light DirLight = {};
    DirLight.Color = Vector4(1, 1, 1, 1);
    DirLight.Direction = Vector3(0.4f, 1.0f, 0.3f);
    DirLight.Intensity = 1.0f;
    PushBindLight(RenderCommands, DirLight);
}

internal void InitGame(game_memory *Memory, game_state *GameState, render_commands *RenderCommands)
{
    InitializeArena(&GameState->WorldArena, Memory->PermanentStorageSize - sizeof(game_state), (uint8 *)Memory->PermanentStorage + sizeof(game_state));

    memory_arena *WorldArena = &GameState->WorldArena;
    SubArena(&GameState->FrameArena, WorldArena, FRAME_ARENA_SIZE);
    SubArena(&GameState->AssetArena, WorldArena, ASSET_ARENA_SIZE);

    LoadAssetsFromEnga(Memory, GameState);
    asset_store *Assets = &GameState->Assets;
    PushAssetsToRender(Assets, RenderCommands);

    GameState->Materials = PushStruct(WorldArena, materials);

    InitMaterials(GameState->Materials);

    EntityStorageInit(&GameState->Storage, WorldArena, ENTITY_CAPACITY);

    InitDebugEditor(GameState);    
    InitCamera(&GameState->Camera, Vector3(0.0f, 4.0f, 4.0f), Vector3(-45.0f, 0.0f, 0.0f), DegToRad(75.0f));
    
    BuildTestScene(GameState);
    BuildHero(GameState);
    PushMaterialsToRender(GameState->Materials, RenderCommands);

    LoadEntity(Memory, 1);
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

#if ENGINE_INTERNAL
    GameState->debug = Controls->Debug;
    GameState->builder = Controls->Debug;
#endif

    UpdateHero(GameState, Controls);
    UpdateCamera(Camera, Controls);

#if ENGINE_INTERNAL
    entity_highlight Highlight = {};
    UpdateDebugEditor(Memory, GameState, RenderCommands, &Highlight);
#endif

    PushBindCamera(RenderCommands, CameraView(Camera), Camera->Position, Camera->FovY);
    AnimateEntities(&GameState->Storage, &GameState->Assets, Controls->dtForFrame);

    PushEntitiesToRender(&GameState->Storage, &GameState->Assets, &GameState->FrameArena, RenderCommands, Highlight);

    UpdateENV(GameState, RenderCommands);
}

extern "C" __declspec(dllexport)
GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
}
