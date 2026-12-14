#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "RenderCommands.h"
#include <stdio.h>

internal void DebugUI(game_memory *Memory, game_state *GameState)
{
	ui_context     *UI      = &GameState->DebugUI;
	entity_storage *Storage = &GameState->Storage;
	gizmo_context  *Gizmo   = &GameState->Gizmo;

	real32 ListWidth = 250.0f;
	real32 RowHeight = 24.0f;
	rect2  ListArea  = rect2(Vector2(20.0f, 20.0f), Vector2(20.0f + ListWidth, 150.0f));

	ui_item Row = BeginScrollList(UI, ListArea);
	for (uint32 Index = 1; Index < Storage->Count; ++Index)
	{
		if (Storage->Entities[Index].Type == Entity_Null)
		{
			continue;
		}

		const char *Name = EntityName(Storage, Index);
		char DefaultName[32];
		if (!Name[0])
		{
			snprintf(DefaultName, sizeof(DefaultName), "Entity %u", Index);
			Name = DefaultName;
		}

		bool32 Selected = (Gizmo->Selected == Index);
		Row = Button(UI, Row.Rect, Side_Bottom, 0.0f, Vector2(ListWidth, RowHeight), Selected, Name);
		if (Row.Clicked)
		{
			Gizmo->Selected = Selected ? ENTITY_STORAGE_NONE : Index;
		}
	}
	EndScrollList(UI);

#if ENGINE_INTERNAL
	ui_item Import = Button(UI, ListArea, Side_Bottom, 8.0f, Vector2(ListWidth, 28.0f), false, "Rebuild assets");
	if (Import.Clicked)
	{
		GameState->AssetImportStatus = RebuildGameAssets(Memory, GameState, UI->Cmd) ? 1 : -1;
	}

	if (GameState->AssetImportStatus)
	{
		const char *Status = GameState->AssetImportStatus > 0 ? "Assets reloaded" : "Import failed. See console.";
		rect2 StatusLine = DPICorrection(UI, Place(Import.Rect, Side_Bottom, 0.0f, Vector2(ListWidth, 20.0f)));
		DrawText(UI->Cmd, &UI->Font, Status, Vector2(StatusLine.Min.X, StatusLine.Max.Y),
		         18.0f * UI->DpiRatio, Vector4(1, 1, 1, 1));
	}
#endif
}

internal void BuildUI(game_memory* Memory, game_state* GameState)
{
	ui_context* DebugUI = &GameState->DebugUI;
	entity_storage* Storage = &GameState->Storage;

	Vector2 CornerAnchor = Vector2(DebugUI->ScreenSize.X - 20.0f, 20.0f);

	real32 ListWidth = 250.0f;
	real32 ListHeight = 150.0f;
	rect2 ListArea = rect2(Vector2(CornerAnchor.X - ListWidth, CornerAnchor.Y), Vector2(CornerAnchor.X, CornerAnchor.Y + ListHeight));

	real32 RowHeight = 24.0f;

	ui_item Row = BeginScrollList(DebugUI, ListArea);

	Row = Button(DebugUI, Row.Rect, Side_Bottom, 0.0f, Vector2(ListWidth, RowHeight), 1, "Name");
	ui_item First = Row;
	Row = Button(DebugUI, Row.Rect, Side_Bottom, 0.0f, Vector2(ListWidth, RowHeight), 1, "Name2");
	EndScrollList(DebugUI);

	Button(DebugUI, First.Rect, Side_Left, 8.0f, Vector2(ListWidth, RowHeight), 1, "Name3");
}
