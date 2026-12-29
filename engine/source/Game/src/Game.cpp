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

    animations      Animations;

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

internal void PushEntitiesToRender(entity_storage *Storage, asset_store *Assets, animations *Animations, memory_arena *FrameArena, render_commands *Commands, entity_highlight Highlight)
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
        if (Entity->AnimSet != AnimSet_None)
        {
            character_anims *Anims = &Animations->Sets[Entity->AnimSet];
            PosedVertices = AssetPoseMesh(Assets, FrameArena, Entity->MeshHandle, Anims->Run, Anims->Idle, Entity->AnimationTime, Entity->IdleWeight);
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

    entity *Floor = AddEntity(&GameState->Storage, Entity_Floor);
    Floor->Transform      = TransformAt(Vector3(0.0f, -2.1f, 0.0f));
    Floor->MeshHandle     = Plane;
    Floor->MaterialParams = Params;
    AppendString(Floor->Name, ENTITY_MAX_NAME, 0, "floor");

    entity *Ball = AddEntity(&GameState->Storage, Entity_Prop);
    Ball->Transform      = TransformAt(Vector3(-2.5f, 0.0f, 0.0f));
    Ball->MeshHandle     = Sphere;
    Ball->MaterialParams = Params;

    entity *Box = AddEntity(&GameState->Storage, Entity_Prop);
    Box->Transform      = TransformAt(Vector3(2.5f, 0.0f, 0.0f));
    Box->MeshHandle     = Cube;
    Box->MaterialParams = Params;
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
    Hero->Transform      = TransformAt(Vector3(2.5f, 0.0f, 0.0f));
    Hero->MeshHandle      = TestMale;
    Hero->MaterialParams  = Params;
    Hero->AnimSet         = AnimSet_Male;
    Hero->IdleWeight      = 1.0f;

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
    DirLight.Intensity = 1.0f;
    PushBindLight(RenderCommands, DirLight);
}

internal void InitGame(game_memory *Memory, game_state *GameState, render_commands *RenderCommands)
{
    InitializeArena(&GameState->WorldArena, Memory->PermanentStorageSize - sizeof(game_state), (uint8 *)Memory->PermanentStorage + sizeof(game_state));

    memory_arena *WorldArena = &GameState->WorldArena;
    SubArena(&GameState->FrameArena, WorldArena, FRAME_ARENA_SIZE);
    SubArena(&GameState->AssetArena, WorldArena, ASSET_ARENA_SIZE);

    LoadAssetsFromEnga(Memory, GameState, RenderCommands);

    InitAnimations(&GameState->Animations, &GameState->Assets);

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

    if (Input->Keys[PlatformKey_Control].EndedDown && Input->Keys['S'].EndedDown && Input->Keys['S'].HalfTransitionCount)
    {
        SaveGame(Memory, GameState);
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

    PushEntitiesToRender(&GameState->Storage, &GameState->Assets, &GameState->Animations, &GameState->FrameArena, RenderCommands, Highlight);

    UpdateENV(GameState, RenderCommands);
}

extern "C" __declspec(dllexport)
GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
}
