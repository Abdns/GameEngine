#pragma once

#include "EditorUI.cpp"

struct entity_highlight
{
    uint32  StorageIndex;
    Vector4 Color;
};

internal void InitDebugEditor(game_state *GameState)
{
    asset_store *Assets    = &GameState->Assets;
    materials   *Materials = GameState->Materials;

    uint32 AxisMesh = GetAssetMeshHandle(Assets, "gizmo_axis");
    uint32 GizmoMaterial = OverlayMaterial(Materials);

    GameState->DebugUI.Font.TextureHandle = AssetHandleByName(Assets->Textures, Assets->TextureCount, "font_atlas");
    GameState->DebugUI.Style = DefaultUIStyle();
    GameState->Gizmo.Style    = DefaultGizmoStyle(AxisMesh, GizmoMaterial);
    GameState->Gizmo.Selected = ENTITY_STORAGE_NONE;
}


internal void UpdateDebugEditor(game_memory *Memory, game_state *GameState, render_commands *Commands, entity_highlight *Highlight)
{
    gizmo_context *Gizmo = &GameState->Gizmo;
    Highlight->StorageIndex = ENTITY_STORAGE_NONE;

    if (!GameState->debug)
    {
        Gizmo->Hot    = 0;
        Gizmo->Active = 0;
        return;
    }

    game_input       *Controls = &GameState->Controls;
    game_mouse_input *Mouse    = &Controls->Mouse;
    entity_storage   *Storage  = &GameState->Storage;
    asset_store      *Assets   = &GameState->Assets;

    BeginUI(&GameState->DebugUI, Commands, Mouse, Controls->UIScale, Controls->ViewportSize);
    DebugUI(Memory, GameState);
    BuildUI(Memory, GameState);

    ray PickRay = CameraRayFromScreen(&GameState->Camera, Mouse->Position, Controls->ViewportSize);

    entity  *Selected         = GetEntity(Storage, Gizmo->Selected);
    Vector3 *SelectedPosition = (Selected && Selected->Type != Entity_Null) ? &Selected->Transform.Position : 0;
    UpdateGizmo(Gizmo, Mouse, Assets, SelectedPosition, PickRay, Commands);

    if (MouseAvailable(Mouse) && Mouse->Pressed)
    {
        Mouse->Consumed = true;
        GizmoUpadeSelectionState(Gizmo, PickEntity(PickRay, Storage, Assets));
    }

    Highlight->StorageIndex = Gizmo->Selected;
    Highlight->Color        = Gizmo->Style.Selected;
}
