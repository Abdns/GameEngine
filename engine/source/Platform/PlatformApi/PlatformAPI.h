#ifndef PLATFORMAPI_H
#define PLATFORMAPI_H

#include "Types.h"
#include "Strings.h"
#include "RenderCommands.h"

#define PLATFORM_READ_ENTIRE_FILE(name)  file_data name(const char *Filename)
typedef PLATFORM_READ_ENTIRE_FILE(platform_read_entire_file);

#define PLATFORM_FREE_FILE_MEMORY(name)  void name(void *Memory)
typedef PLATFORM_FREE_FILE_MEMORY(platform_free_file_memory);

#define PLATFORM_WRITE_ENTIRE_FILE(name) bool32 name(const char *Filename, uint32 MemorySize, void *Memory)
typedef PLATFORM_WRITE_ENTIRE_FILE(platform_write_entire_file);

typedef void platform_file_callback(const char *Filename, void *UserData);

#define PLATFORM_FOR_EACH_FILE(name) void name(const char *Directory, platform_file_callback *Callback, void *UserData)
typedef PLATFORM_FOR_EACH_FILE(platform_for_each_file);

#if ENGINE_INTERNAL
#define DEBUG_PLATFORM_WRITE_ENTIRE_FILE(name) bool32 name(char* Filename, uint32 MemorySize, void* Memory)
typedef DEBUG_PLATFORM_WRITE_ENTIRE_FILE(debug_platform_write_entire_file);
typedef file_data platform_build_asset_pack();
#endif


struct game_memory
{
    bool32 IsInitialized;

    uint64 PermanentStorageSize;
    void*  PermanentStorage;

    uint64 DebugStorageSize;
    void*  DebugStorage;

    platform_read_entire_file*  PlatformReadEntireFile;
    platform_write_entire_file* PlatformWriteEntireFile;
    platform_free_file_memory*  PlatformFreeFileMemory;
    platform_for_each_file*     PlatformForEachFile;


#if ENGINE_INTERNAL
    debug_platform_write_entire_file* DEBUGPlatformWriteEntireFile;
    platform_build_asset_pack* PlatformBuildAssetPack;
#endif

};

struct platform_button_state
{
    int32  HalfTransitionCount;
    bool32 EndedDown;
};

struct platform_gamepad_input
{
    bool32 IsConnected;
    uint16 Buttons; // XInput button bits.
    int16  LeftStickX, LeftStickY;
    int16  RightStickX, RightStickY;
    uint8  LeftTrigger, RightTrigger;
};

enum platform_key
{
    PlatformKey_Shift   = 0x10,
    PlatformKey_Control = 0x11,
};

struct platform_input
{
    real32 dtForFrame;

    platform_button_state Keys[256];
    platform_button_state MouseButtons[5];
    int32 MouseX, MouseY, MouseZ;
    int32 LastMouseX, LastMouseY;
    platform_gamepad_input Gamepads[4];

    int32 RenderWidth;
    int32 RenderHeight;
    real32 UIScale;
};

struct game_sound_output_buffer
{
    int    SamplesPerSecond;
    int    SampleCount;
    int16* Samples;
};

#define GAME_UPDATE_AND_RENDER(name) void name(game_memory* Memory, const platform_input* Input, render_commands* RenderCommands)
typedef GAME_UPDATE_AND_RENDER(game_update_and_render);

#define GAME_GET_SOUND_SAMPLES(name) void name(game_memory* Memory, game_sound_output_buffer* SoundBuffer)
typedef GAME_GET_SOUND_SAMPLES(game_get_sound_samples);

#endif
