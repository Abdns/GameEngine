#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "RenderCommands.h"
#include <stdio.h>

internal void DebugUI(game_memory *Memory, game_state *GameState)
{
	ui_context *UI = &GameState->UI;

	rect2 ListRect = rect2(Vector2(20.0f, 20.0f), Vector2(280.0f, 152.0f));

	entity_storage *Storage = &GameState->Storage;

	real32 RowHeight = 24.0f;

	Layout List = ScrollList(UI, CreateLayout(UI, ListRect.Min), ListRect);

	for (uint32 Index = 1; Index < Storage->Count; ++Index)
	{
		if (Storage->BaseEntities[Index].SimVariant.Type == Entity_Null)
		{
			continue;
		}

		rect2 Row = LayoutRow(&List, RowHeight);

		const char *Name = LowEntityName(Storage, Index);
		char DefaultName[32];
		if (!Name[0])
		{
			snprintf(DefaultName, sizeof(DefaultName), "Entity %u", Index);
			Name = DefaultName;
		}
		bool32 Selected = (GameState->Gizmo.Selected == Index);
		if (Button(UI, List, Row, Selected, Name))
		{
			GameState->Gizmo.Selected = Selected ? ENTITY_STORAGE_NONE : Index;
		}
	}

#if ENGINE_INTERNAL
	Layout Assets = CreateLayout(UI, Vector2(20.0f, 160.0f));
	Assets.Width = 260.0f * UI->DpiRatio;
	rect2 ImportButton = LayoutRow(&Assets, 28.0f);
	if (Button(UI, Assets, ImportButton, false, "Rebuild assets"))
	{
		GameState->AssetImportStatus = RebuildGameAssets(Memory, GameState, UI->Cmd) ? 1 : -1;
	}
	if (GameState->AssetImportStatus)
	{
		const char *Status = GameState->AssetImportStatus > 0 ? "Assets reloaded" : "Import failed. See console.";
		DrawText(UI->Cmd, &UI->Font, Status, Assets.Pivot + Vector2(0.0f, 20.0f * UI->DpiRatio),
		         18.0f * UI->DpiRatio, Vector4(1, 1, 1, 1));
	}
#endif
}
