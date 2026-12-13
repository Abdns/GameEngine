#pragma once

#include "EditorUI.cpp"

internal void InitTools(game_state *GameState)
{
    asset_store *Assets    = &GameState->Assets;
    materials   *Materials = GameState->Materials;

    uint32 AxisMeshes[GIZMO_AXIS_COUNT];
    AxisMeshes[0] = GetAssetMeshHandle(Assets, "gizmo_axis_x");
    AxisMeshes[1] = GetAssetMeshHandle(Assets, "gizmo_axis_y");
    AxisMeshes[2] = GetAssetMeshHandle(Assets, "gizmo_axis_z");

    uint32 GizmoMaterial = OverlayMaterial(Materials);

    GameState->UI.Font.TextureHandle = AssetHandleByName(Assets->Textures, Assets->TextureCount, "font_atlas");
    GameState->UI.Style = DefaultUIStyle();
    GameState->Gizmo.Style    = DefaultGizmoStyle(AxisMeshes, GizmoMaterial);
    GameState->Gizmo.Selected = ENTITY_STORAGE_NONE;
}

struct entity_highlight
{
    uint32  StorageIndex;
    Vector4 Color;
};

internal void UpdateDebugEditor(game_memory *Memory, game_state *GameState, render_commands *Commands, entity_highlight *Highlight)
{
    game_input *Controls = &GameState->Controls;
    gizmo_context *Gizmo = &GameState->Gizmo;
    if (!IsDebugMode(Controls))
    {
        Gizmo->Hot = 0;
        Gizmo->Active = 0;
        Highlight->StorageIndex = ENTITY_STORAGE_NONE;
        return;
    }

    game_mouse_input *Mouse = &Controls->Mouse;
    BeginUI(&GameState->UI, Commands, Mouse, Controls->UIScale, Controls->ViewportSize);
    DebugUI(Memory, GameState);
    BuildUI(Memory, GameState);

    ray PickRay = CameraRayFromScreen(&GameState->Camera, Mouse->Position.X, Mouse->Position.Y, Controls->ViewportSize.X, Controls->ViewportSize.Y);

    entity *Selected = GetEntity(&GameState->Storage, Gizmo->Selected);
    if (Selected && Selected->Type == Entity_Null)
    {
        Selected = 0;
    }

    UpdateGizmo(Gizmo, Mouse, &GameState->Assets, Selected ? &Selected->Transform.Position : 0, PickRay, Commands);

    if (MouseAvailable(Mouse) && Mouse->Pressed)
    {
        Mouse->Consumed = true;
        GizmoSelect(Gizmo, PickEntity(PickRay, &GameState->Storage, &GameState->Assets));
    }
    Highlight->StorageIndex = Gizmo->Selected;
    Highlight->Color = Gizmo->Style.Selected;
}
