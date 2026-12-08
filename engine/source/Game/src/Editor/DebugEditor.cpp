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

internal uint32 UpdateDebugEditor(game_memory *Memory, game_state *GameState, entity_list *Active, world_position Origin, render_commands *Commands)
{
    game_input *Controls = &GameState->Controls;
    gizmo_context *Gizmo = &GameState->Gizmo;
    if (!IsDebugMode(Controls))
    {
        Gizmo->Hot = 0;
        Gizmo->Active = 0;
        return ENTITY_STORAGE_NONE;
    }

    game_mouse_input *Mouse = &Controls->Mouse;
    BeginUI(&GameState->UI, Commands, Mouse, Controls->UIScale);
    DebugUI(Memory, GameState);

    Vector3 CameraRelativeP = WorldSubtract(GameState->World, &GameState->Camera.Position, &Origin);
    ray PickRay = CameraRayFromScreen(&GameState->Camera, CameraRelativeP, Mouse->Position.X, Mouse->Position.Y, Controls->ViewportSize.X, Controls->ViewportSize.Y);

    base_entity *Selected = GetLowEntity(&GameState->Storage, Gizmo->Selected);
    if (Selected && Selected->SimVariant.Type == Entity_Null)
    {
        Selected = 0;
    }

    Vector3 SelectedP = Selected ? WorldSubtract(GameState->World, &Selected->Position, &Origin) : Vector3(0.0f, 0.0f, 0.0f);
    if (UpdateGizmo(Gizmo, Mouse, &GameState->Assets, Selected ? &SelectedP : 0, PickRay, Commands))
    {
        ChangeEntityLocation(&GameState->WorldArena, GameState->World, &GameState->Storage, Gizmo->Selected, MapIntoChunkSpace(GameState->World, Origin, SelectedP));
    }

    if (MouseAvailable(Mouse) && Mouse->Pressed)
    {
        Mouse->Consumed = true;
        GizmoSelect(Gizmo, PickEntity(PickRay, GameState->World, &GameState->Storage, Active, Origin, &GameState->Assets));
    }
    return Gizmo->Selected;
}
