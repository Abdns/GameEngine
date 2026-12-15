#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "RenderCommands.h"
#include "Strings.h"

internal void DebugUI(game_memory *Memory, game_state *GameState, ui_context *UI, uint32 SelectedIndex)
{
	entity *Entity = GetEntity(&GameState->Storage, SelectedIndex);
	if (!Entity)
	{
		return;
	}

	transform *Transform = &Entity->Transform;

	char Id[64];
	uint32 At = AppendString(Id, 64, 0, "Id: ");
	AppendUInt32(Id, 64, At, Entity->Id);

	char Position[64];
	At = AppendString(Position, 64, 0, "Position:");
	for (uint32 Index = 0; Index < 3; ++Index)
	{
		At = AppendString(Position, 64, At, " ");
		At = AppendReal32(Position, 64, At, Transform->Position.Elements[Index]);
	}

	char Rotation[64];
	At = AppendString(Rotation, 64, 0, "Rotation:");
	for (uint32 Index = 0; Index < 4; ++Index)
	{
		At = AppendString(Rotation, 64, At, " ");
		At = AppendReal32(Rotation, 64, At, Transform->Orientation.Elements[Index]);
	}

	char Scale[64];
	At = AppendString(Scale, 64, 0, "Scale:");
	for (uint32 Index = 0; Index < 3; ++Index)
	{
		At = AppendString(Scale, 64, At, " ");
		At = AppendReal32(Scale, 64, At, Transform->Scale.Elements[Index]);
	}

	Vector2 Size = Vector2(320.0f, 24.0f);
	ui_item Anchor = {};
	Anchor.Rect = rect2(Vector2(20.0f, 20.0f), Vector2(20.0f + Size.X, 20.0f));

	Panel(UI, Anchor.Rect, Side_Bottom, 0.0f, Vector2(Size.X, 5.0f * Size.Y + 8.0f));

	Anchor = Label(UI, Anchor.Rect, Side_Bottom, 0.0f, Size, Id);
	Anchor = Label(UI, Anchor.Rect, Side_Bottom, 0.0f, Size, Position);
	Anchor = Label(UI, Anchor.Rect, Side_Bottom, 0.0f, Size, Rotation);
	Anchor = Label(UI, Anchor.Rect, Side_Bottom, 0.0f, Size, Scale);

	if (Button(UI, Anchor.Rect, Side_Bottom, 8.0f, Size, false, "Save as prefab").Clicked)
	{
		SavePrefab(Memory, GameState, Entity);
	}
}

internal void BuildUI(game_memory* Memory, game_state* GameState, ui_context* UI)
{
	entity_storage* Storage = &GameState->Storage;

	Vector2 Size = Vector2(250.0f, 24.0f);
	rect2 Area = rect2(Vector2(UI->ScreenSize.X - 20.0f - Size.X, 20.0f), Vector2(UI->ScreenSize.X - 20.0f, 320.0f));

	ui_item Anchor = BeginScrollList(UI, Area);
	for (uint32 Index = 0; Index < Storage->PrefabCount; ++Index)
	{
		entity* Prefab = &Storage->Prefabs[Index];

		Anchor = Button(UI, Anchor.Rect, Side_Bottom, 0.0f, Size, false, Prefab->Name);
		if (Anchor.Clicked)
		{
			camera* Camera = &GameState->Camera;
			ray Ray = { Camera->Position, GetCameraBasis(Camera).Forward };

			real32 Distance = 5.0f;
			PickEntity(Ray, Storage, &GameState->Assets, &Distance);

			SpawnPrefab(Storage, Prefab, Ray.Origin + Distance * Ray.Direction);
		}
	}
	EndScrollList(UI);
}
