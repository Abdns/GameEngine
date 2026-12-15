#pragma once

#include "Gizmo.cpp"
#include "EditorUI.cpp"

struct debug_editor_context
{
    uint8 Enabled;
    uint8 Builder;

    uint32 Selected;

    ui_context    UI;
    gizmo_context Gizmo;

    int32 AssetImportStatus;
};

struct entity_highlight
{
    uint32  StorageIndex;
    Vector4 Color;
};

internal void EditorUpdateSelection(debug_editor_context *Editor, uint32 StorageIndex)
{
    if (Editor->Selected == ENTITY_STORAGE_NONE && StorageIndex != ENTITY_STORAGE_NONE)
    {
        Editor->Selected = StorageIndex;
    }
    else if (Editor->Selected != ENTITY_STORAGE_NONE)
    {
        Editor->Selected = ENTITY_STORAGE_NONE;
    }
}

internal debug_editor_context *GetDebugEditor(game_memory *Memory)
{
    Assert(sizeof(debug_editor_context) <= Memory->DebugStorageSize);

    return (debug_editor_context *)Memory->DebugStorage;
}

internal void InitDebugEditor(game_memory *Memory, game_state *GameState)
{
    debug_editor_context *Editor = GetDebugEditor(Memory);

    asset_store *Assets    = &GameState->Assets;
    materials   *Materials = GameState->Materials;

    uint32 AxisMesh = GetAssetMeshHandle(Assets, "gizmo_axis");
    uint32 GizmoMaterial = OverlayMaterial(Materials);

    Editor->UI.Font.TextureHandle = AssetHandleByName(Assets->Textures, Assets->TextureCount, "font_atlas");
    Editor->UI.Style              = DefaultUIStyle();
    Editor->Gizmo.Style           = DefaultGizmoStyle(AxisMesh, GizmoMaterial);
    Editor->Gizmo.HotAxis         = GIZMO_AXIS_NONE;
    Editor->Gizmo.ActiveAxis      = GIZMO_AXIS_NONE;
    Editor->Selected              = ENTITY_STORAGE_NONE;
}


internal void UpdateDebugEditor(game_memory *Memory, game_state *GameState, render_commands *Commands, entity_highlight *Highlight)
{
    Highlight->StorageIndex = ENTITY_STORAGE_NONE;

#if ENGINE_INTERNAL
    debug_editor_context *Editor   = GetDebugEditor(Memory);
    gizmo_context        *Gizmo    = &Editor->Gizmo;
    game_input           *Controls = &GameState->Controls;

    Editor->Enabled = Controls->Debug;
    Editor->Builder = Controls->Debug && Controls->Build;

    if (Editor->Enabled)
    {
        game_mouse_input *Mouse   = &Controls->Mouse;
        entity_storage   *Storage = &GameState->Storage;
        asset_store      *Assets  = &GameState->Assets;

        BeginUI(&Editor->UI, Commands, Mouse, Controls->UIScale, Controls->ViewportSize);
        DebugUI(Memory, GameState, &Editor->UI, &Editor->Selected, &Editor->AssetImportStatus);
        if (Editor->Builder)
        {
            BuildUI(Memory, GameState, &Editor->UI);
        }

        ray PickRay = CameraRayFromScreen(&GameState->Camera, Mouse->Position, Controls->ViewportSize);

        entity  *Selected         = GetEntity(Storage, Editor->Selected);
        Vector3 *SelectedPosition = (Selected && Selected->Type != Entity_Null) ? &Selected->Transform.Position : 0;
        UpdateGizmo(Gizmo, Mouse, Assets, SelectedPosition, PickRay, Commands);

        if (MouseAvailable(Mouse) && Mouse->Pressed)
        {
            Mouse->Consumed = true;
            EditorUpdateSelection(Editor, PickEntity(PickRay, Storage, Assets));
        }

        Highlight->StorageIndex = Editor->Selected;
        Highlight->Color        = Gizmo->Style.Selected;
    }
    else
    {
        Gizmo->HotAxis    = GIZMO_AXIS_NONE;
        Gizmo->ActiveAxis = GIZMO_AXIS_NONE;
    }
#endif
}
