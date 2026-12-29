#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "PlatformAPI.h"

struct game_mouse_input
{
    Vector2 Position;
    Vector2 Delta;
    int32   Wheel;
    bool32  Down;
    bool32  Pressed;
    bool32  Released;
    bool32  LookDown;

    bool32 Consumed;
    bool32 OverUI;
};

struct game_time
{
    real32 Delta;
    real64 Total;
    uint64 Frame;
};

struct game_input
{
    game_mouse_input Mouse;
    game_time        Time;

    Vector3 MoveAxis;
    bool32  Rotate;
    bool32  Scale;

    Vector2 ViewportSize;
    real32  UIScale;
    uint8   Save;
#if ENGINE_INTERNAL
    uint8   Debug;
    uint8   Build;
#endif
};


internal bool32 MouseAvailable(const game_mouse_input *Mouse)
{
    return !Mouse->Consumed && !Mouse->OverUI;
}

internal void BindInput(game_input *Controls, const platform_input *Input)
{
    const platform_button_state *Select = &Input->MouseButtons[0];
    const platform_button_state *Look   = &Input->MouseButtons[2];

    game_mouse_input *Mouse = &Controls->Mouse;
    Mouse->Position = Vector2((real32)Input->MouseX, (real32)Input->MouseY);
    Mouse->Delta    = Vector2((real32)(Input->MouseX - Input->LastMouseX), (real32)(Input->MouseY - Input->LastMouseY));
    Mouse->Wheel    = Input->MouseZ;
    Mouse->Down     = Select->EndedDown;
    Mouse->Pressed  = Select->EndedDown && Select->HalfTransitionCount;
    Mouse->Released = !Select->EndedDown && Select->HalfTransitionCount;
    Mouse->LookDown = Look->EndedDown;
    Mouse->Consumed = false;
    Mouse->OverUI   = false;

    const platform_button_state *Keys = Input->Keys;
    Controls->Rotate = Keys[PlatformKey_Control].EndedDown;
    Controls->Scale  = Keys[PlatformKey_Shift].EndedDown;

    Controls->MoveAxis = Vector3(0.0f, 0.0f, 0.0f);
    if (Keys['D'].EndedDown) Controls->MoveAxis.X += 1.0f;
    if (Keys['A'].EndedDown) Controls->MoveAxis.X -= 1.0f;
    if (Keys['E'].EndedDown) Controls->MoveAxis.Y += 1.0f;
    if (Keys['Q'].EndedDown) Controls->MoveAxis.Y -= 1.0f;
    if (Keys['W'].EndedDown) Controls->MoveAxis.Z += 1.0f;
    if (Keys['S'].EndedDown) Controls->MoveAxis.Z -= 1.0f;

#if ENGINE_INTERNAL
    if (Keys['V'].EndedDown && Keys['V'].HalfTransitionCount)                   Controls->Debug = !Controls->Debug;
    if (Keys['B'].EndedDown && Keys['B'].HalfTransitionCount&& Controls->Debug) Controls->Build = !Controls->Build;

#endif

    Controls->Time.Delta  = Input->dtForFrame;
    Controls->Time.Total += Input->dtForFrame;
    ++Controls->Time.Frame;

    Controls->UIScale      = Input->UIScale;
    Controls->ViewportSize = Vector2((real32)Input->RenderWidth, (real32)Input->RenderHeight);
}
