#pragma once

#include "Types.h"
#include "Memory.h"
#include "EngineMath.h"
#include "PlatformAPI.h"
#include "RenderCommands.h"
#include "GameInput.cpp"
#include "Text.cpp"

#define UI_WHEEL_DELTA 120
#define UI_WHEEL_STEP  24.0f

#define Side_Left   Vector2(-1.0f,  0.0f)
#define Side_Right  Vector2( 1.0f,  0.0f)
#define Side_Top    Vector2( 0.0f, -1.0f)
#define Side_Bottom Vector2( 0.0f,  1.0f)

struct ui_item
{
	rect2  Rect;
	bool32 Clicked;
};

enum ui_interaction_type
{
	UIInteraction_None = 0,
	UIInteraction_Hover,
	UIInteraction_Click,
	UIInteraction_ToggleBool,
	UIInteraction_DragReal32,
};

struct ui_interaction
{
	uint32 Type;
	real32 Scroll;
};

struct ui_style
{
	Vector4 PanelColor;
	Vector4 WidgetColor;
	Vector4 HotColor;
	Vector4 ActiveColor;
};

struct ui_context
{
	render_commands *Cmd;
	game_mouse_input *Mouse;
	real32 DpiRatio;
	Vector2 ScreenSize;
	ui_style Style;
	font_atlas Font;

	real32 Scroll;

	rect2  Clip;
	bool32 Clipped;
};

internal void BeginUI(ui_context *DebugUI, render_commands *Cmd, game_mouse_input *Mouse, real32 DpiRatio, Vector2 ViewportSize)
{
	DebugUI->Cmd = Cmd;
	DebugUI->Mouse = Mouse;
	DebugUI->DpiRatio = DpiRatio;
	DebugUI->ScreenSize = ViewportSize * (1.0f / DpiRatio);
	DebugUI->Clipped = false;
}

internal ui_style DefaultUIStyle()
{
	ui_style Style;

	Style.PanelColor = Vector4(0.025f, 0.14f, 0.16f, 0.92f);
	Style.WidgetColor = Vector4(0.08f, 0.22f, 0.24f, 0.95f);
	Style.HotColor = Vector4(0.18f, 0.36f, 0.38f, 0.95f);
	Style.ActiveColor = Vector4(0.82f, 0.72f, 0.59f, 1.0f);

	return Style;
}

internal rect2 Place(rect2 Other, Vector2 Side, real32 Gap, Vector2 Size)
{
	Vector2 OtherCenter = 0.5f * (Other.Min + Other.Max);
	Vector2 Distance = 0.5f * ((Other.Max - Other.Min) + Size) + Vector2(Gap, Gap);
	Vector2 Center = OtherCenter + Vector2(Side.X * Distance.X, Side.Y * Distance.Y);

	return rect2(Center - 0.5f * Size, Center + 0.5f * Size);
}

internal rect2 DPICorrection(ui_context *DebugUI, rect2 Rect)
{
	return rect2(Rect.Min * DebugUI->DpiRatio, Rect.Max * DebugUI->DpiRatio);
}

internal rect2 ClipRect(rect2 Rect, rect2 Clip)
{
	Rect.Min.X = Maximum(Rect.Min.X, Clip.Min.X);
	Rect.Min.Y = Maximum(Rect.Min.Y, Clip.Min.Y);
	Rect.Max.X = Minimum(Rect.Max.X, Clip.Max.X);
	Rect.Max.Y = Minimum(Rect.Max.Y, Clip.Max.Y);

	return Rect;
}

internal ui_interaction CheckUIInteraction(ui_context *DebugUI, rect2 Rect)
{
	ui_interaction interaction = {};

	if (PointInRect2(DebugUI->Mouse->Position, Rect))
	{
		interaction.Type = UIInteraction_Hover;
		if (DebugUI->Mouse->Pressed)
		{
			interaction.Type = UIInteraction_Click;
		}
		interaction.Scroll = (real32)DebugUI->Mouse->Wheel / (real32)UI_WHEEL_DELTA;
	}

	return interaction;
}

internal ui_item Panel(ui_context *DebugUI, rect2 After, Vector2 Side, real32 Gap, Vector2 Size)
{
	ui_item Item = {};
	Item.Rect = Place(After, Side, Gap, Size);

	rect2 rect = DPICorrection(DebugUI, Item.Rect);
	PushRenderRect(DebugUI->Cmd, rect.Min, rect.Max, DebugUI->Style.PanelColor);

	return Item;
}

internal ui_item Label(ui_context *DebugUI, rect2 After, Vector2 Side, real32 Gap, Vector2 Size, const char *Text)
{
	ui_item Item = {};
	Item.Rect = Place(After, Side, Gap, Size);

	rect2 rect = DPICorrection(DebugUI, Item.Rect);
	real32 TextSize = 18.0f * DebugUI->DpiRatio;
	real32 CenterY = 0.5f * (rect.Min.Y + rect.Max.Y);

	DrawText(DebugUI->Cmd, &DebugUI->Font, Text, Vector2(rect.Min.X, CenterY + 0.5f * TextSize), TextSize, Vector4(1.0f, 1.0f, 1.0f, 1.0f));

	return Item;
}

internal ui_item Button(ui_context *DebugUI, rect2 After, Vector2 Side, real32 Gap, Vector2 Size, bool32 Selected, const char *Label = 0)
{
	ui_item Item = {};
	Item.Rect = Place(After, Side, Gap, Size);

	rect2 Full = DPICorrection(DebugUI, Item.Rect);
	rect2 rect = DebugUI->Clipped ? ClipRect(Full, DPICorrection(DebugUI, DebugUI->Clip)) : Full;
	if (rect.Max.X <= rect.Min.X || rect.Max.Y <= rect.Min.Y)
	{
		return Item;
	}

	ui_interaction interaction = CheckUIInteraction(DebugUI, rect);

	Vector4 color = Selected ? DebugUI->Style.ActiveColor : DebugUI->Style.WidgetColor;
	bool32 clicked = false;

	if (interaction.Type != UIInteraction_None)
	{
		DebugUI->Mouse->OverUI = true;
	}

	if (interaction.Type == UIInteraction_Hover)
	{
		color = DebugUI->Style.HotColor;
	}

	if (interaction.Type == UIInteraction_Click)
	{
		color   = DebugUI->Style.ActiveColor;
		clicked = true;
	}

	PushRenderRect(DebugUI->Cmd, rect.Min, rect.Max, color);

	if (Label)
	{
		bool32 Active = clicked || (Selected && interaction.Type == UIInteraction_None);
		Vector4 TextColor = Active ? Vector4(0.025f, 0.09f, 0.10f, 1.0f) : Vector4(1.0f, 1.0f, 1.0f, 1.0f);
		real32 TextSize = 23.272728f * DebugUI->DpiRatio;
		real32 CenterY = 0.5f * (Full.Min.Y + Full.Max.Y);
		Vector2 TextBottomLeft(Full.Min.X, CenterY + 0.5f * TextSize);

		DrawText(DebugUI->Cmd, &DebugUI->Font, Label, TextBottomLeft, TextSize, TextColor);
	}

	Item.Clicked = clicked;

	return Item;
}

internal ui_item BeginScrollList(ui_context *DebugUI, rect2 Area)
{
	rect2 rect = DPICorrection(DebugUI, Area);

	ui_interaction interaction = CheckUIInteraction(DebugUI, rect);
	if (interaction.Type != UIInteraction_None)
	{
		DebugUI->Mouse->OverUI = true;
	}

	DebugUI->Scroll -= interaction.Scroll * UI_WHEEL_STEP;
	DebugUI->Scroll  = Maximum(0.0f, DebugUI->Scroll);

	PushRenderRect(DebugUI->Cmd, rect.Min, rect.Max, DebugUI->Style.PanelColor);

	DebugUI->Clip    = Area;
	DebugUI->Clipped = true;

	real32 Top = Area.Min.Y - DebugUI->Scroll;

	ui_item Item = {};
	Item.Rect = rect2(Vector2(Area.Min.X, Top), Vector2(Area.Max.X, Top));

	return Item;
}

internal void EndScrollList(ui_context *DebugUI)
{
	DebugUI->Clipped = false;
}
