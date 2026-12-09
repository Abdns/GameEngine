#pragma once

#include "Types.h"
#include "RenderCommands.h"
#include "RenderDescription.h"

#define MAX_GAME_MATERIALS 64

struct materials
{
    uint32   Count;
    material Items[MAX_GAME_MATERIALS];
};

internal void InitMaterials(materials *Materials)
{
    *Materials = {};
}

internal uint32 AddMaterial(materials* Materials, material Material)
{
    if (Materials->Count >= MAX_GAME_MATERIALS)
    {
        Assert(!"Material array is full");
        return MATERIAL_NONE;
    }

    uint32 Index = Materials->Count++;
    Materials->Items[Index] = Material;

    return Index;
}

internal material_params MatParams(uint32 Handle, const uint32 *TextureHandles, uint32 TextureCount, Vector4 Color)
{
    material_params Params = {};
    Params.SharedMatIndex = Handle;
    Assert(TextureCount <= MAX_MATERIAL_TEXTURES);
    Params.TextureCount = TextureCount;
    for (uint32 Index = 0; Index < TextureCount; ++Index)
    {
        Params.TextureHandles[Index] = TextureHandles[Index];
    }
    Params.Color = Color;

    return Params;
}

internal material DefaultMaterial()
{
    pipline_state State = {};
    State.CullMode = Cull_None;
    State.BlendMode = Blend_Opaque;
    State.DepthTest = true;
    State.DepthWrite = true;

    material Material = {};
    Material.Pipeline      = Pipeline_Unlit;
    Material.PiplineState  = State;
    Material.Queue         = Queue_Opaque;
    Material.PropPack = PiplineStateHash(State);

    return Material;
}

internal uint32 UnlitMaterial(materials *Materials)
{
    return AddMaterial(Materials, DefaultMaterial());
}

internal uint32 OverlayMaterial(materials *Materials)
{
    material Material = DefaultMaterial();
    Material.PiplineState.DepthTest  = false;
    Material.PiplineState.DepthWrite = false;
    Material.Queue = Queue_Overlay;
    Material.PropPack = PiplineStateHash(Material.PiplineState);

    return AddMaterial(Materials, Material);
}

internal uint32 LitMaterial(materials *Materials)
{
    material Material = DefaultMaterial();
    Material.Pipeline = Pipeline_Lit;

    return AddMaterial(Materials, Material);
}


internal void PushMaterialsToRender(materials* Materials, render_commands* Commands)
{
    for (uint32 Index = 0; Index < Materials->Count; ++Index)
    {
        material* Material = &Materials->Items[Index];
        PushLoadMaterial(Commands, Index, Material);
    }
}
