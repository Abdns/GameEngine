#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "PlatformAPI.h"
#include "RenderCommands.h"
#include "GameInput.cpp"
#include "AssetStore.cpp"
#include "Entity.cpp"
#include "Camera.cpp"
#include "Collider.cpp"

#define GIZMO_AXIS_COUNT 3
#define GIZMO_AXIS_NONE  0xFFFFFFFF

struct gizmo_style
{
    Vector4 Base;
    Vector4 Hot;
    Vector4 Active;
    Vector4 Selected;

    uint32  AxisMesh;
    Vector4 AxisColor[GIZMO_AXIS_COUNT];

    uint32 Material;
};

struct gizmo_context
{
    game_mouse_input *Mouse;

    uint32 HotAxis;
    uint32 ActiveAxis;

    Vector3 GrabOffset;

    gizmo_style      Style;
    render_commands *Commands;

    bool32 Rotate;
    bool32 Scale;
};

internal gizmo_style DefaultGizmoStyle(uint32 AxisMesh, uint32 Material)
{
    gizmo_style Style = {};

    Style.Base     = Vector4(0.16f, 0.18f, 0.24f, 0.85f);
    Style.Hot      = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
    Style.Active   = Vector4(0.15f, 0.45f, 0.90f, 0.95f);
    Style.Selected = Vector4(1.0f, 0.85f, 0.2f, 1.0f);

    Style.AxisColor[0] = Vector4(0.90f, 0.20f, 0.20f, 1.0f);
    Style.AxisColor[1] = Vector4(0.30f, 0.85f, 0.30f, 1.0f);
    Style.AxisColor[2] = Vector4(0.25f, 0.45f, 0.95f, 1.0f);

    Style.AxisMesh = AxisMesh;
    Style.Material = Material;

    return Style;
}

internal Vector4 GizmoUpdateAxisColor(gizmo_context *Gizmo, uint32 AxisIndex)
{
    if (Gizmo->ActiveAxis == AxisIndex)
    {
        return Gizmo->Style.Active;
    }

    if (Gizmo->HotAxis == AxisIndex)
    {
        return Gizmo->Style.Hot;
    }

    return Gizmo->Style.AxisColor[AxisIndex];
}

internal Vector3 GizmoAxisDirection(uint32 AxisIndex)
{
    Vector3 Result = Vector3(0.0f, 0.0f, 0.0f);
    Result.Elements[AxisIndex] = 1.0f;

    return Result;
}

internal Quaternion GizmoAxisRotation(uint32 AxisIndex)
{
    Quaternion Rotations[GIZMO_AXIS_COUNT] =
    {
        QuatIdentity(),
        QuatFromAxisAngle(Vector3(0.0f, 0.0f, 1.0f), 0.5f * Pi32),
        QuatFromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), -0.5f * Pi32),
    };

    return Rotations[AxisIndex];
}

internal bool32 ClosestPointOnAxis(Vector3 Origin, Vector3 Direction, ray Ray, Vector3 *PointOnAxis)
{
    Vector3 ToOrigin = Origin - Ray.Origin;

    real32 Along = Dot(Direction, Ray.Direction);
    real32 Denom = 1.0f - Along * Along;

    if (Denom < 1e-4f)
    {
        return false;
    }

    real32 OnAxis = Dot(Direction, ToOrigin);
    real32 OnRay  = Dot(Ray.Direction, ToOrigin);

    *PointOnAxis = Origin + ((Along * OnRay - OnAxis) / Denom) * Direction;

    return true;
}

internal bool32 GizmoRayHitsAxis(gizmo_context *Gizmo, asset_store *Assets, Vector3 Position, Quaternion Rotation, ray PickRay)
{
    ray LocalRay;
    LocalRay.Origin    = QuatInverseRotate(Rotation, PickRay.Origin - Position);
    LocalRay.Direction = QuatInverseRotate(Rotation, PickRay.Direction);

    loaded_mesh *Mesh = &Assets->Meshes[Gizmo->Style.AxisMesh];

    real32 Distance;

    return RayIntersectsMesh(Mesh, LocalRay, &Distance);
}

internal bool32 Axis(gizmo_context *Gizmo, asset_store *Assets, ray PickRay, transform *Transform)
{
    bool32 Moved = false;
    Vector3 *Position = &Transform->Position;

    for (uint32 AxisIndex = 0; AxisIndex < GIZMO_AXIS_COUNT; ++AxisIndex)
    {
        Vector3    Direction = GizmoAxisDirection(AxisIndex);
        Quaternion Rotation  = GizmoAxisRotation(AxisIndex);

        if (Gizmo->ActiveAxis == AxisIndex)
        {
            Gizmo->Mouse->Consumed = true;

            Vector3 OnAxis;
            if (ClosestPointOnAxis(*Position, Direction, PickRay, &OnAxis))
            {
                Vector3 Target = OnAxis + Gizmo->GrabOffset;
                real32  Drag   = Dot(Target - *Position, Direction);

                if (Gizmo->Scale)
                {
                    Transform->Scale.Elements[AxisIndex] = Maximum(0.1f, Transform->Scale.Elements[AxisIndex] + Drag);
                    Gizmo->GrabOffset = Gizmo->GrabOffset - Drag * Direction;
                }
                else if (Gizmo->Rotate)
                {
                    Transform->Orientation = QuatNormalize(QuatMultiply(QuatFromAxisAngle(Direction, Drag), Transform->Orientation));
                    Gizmo->GrabOffset = Gizmo->GrabOffset - Drag * Direction;
                }
                else
                {
                    *Position = Target;
                }

                Moved = true;
            }

            if (Gizmo->Mouse->Released)
            {
                Gizmo->ActiveAxis = GIZMO_AXIS_NONE;
            }
        }
        else if (Gizmo->ActiveAxis == GIZMO_AXIS_NONE && MouseAvailable(Gizmo->Mouse) && GizmoRayHitsAxis(Gizmo, Assets, *Position, Rotation, PickRay))
        {
            Gizmo->HotAxis         = AxisIndex;
            Gizmo->Mouse->Consumed = true;

            if (Gizmo->Mouse->Pressed)
            {
                Vector3 OnAxis;
                if (ClosestPointOnAxis(*Position, Direction, PickRay, &OnAxis))
                {
                    Gizmo->ActiveAxis = AxisIndex;
                    Gizmo->GrabOffset = *Position - OnAxis;
                }
            }
        }

        Matrix4 Model = Mat4Rigid(*Position, Rotation);
        material_params Params = {};
        Params.MatIndex = Gizmo->Style.Material;
        Params.Color = GizmoUpdateAxisColor(Gizmo, AxisIndex);
        PushRenderMesh(Gizmo->Commands, Model, Gizmo->Style.AxisMesh, Params);
    }

    return Moved;
}

internal void UpdateGizmo(gizmo_context *Gizmo, game_input *Controls, asset_store *Assets, transform *SelectedTransform, ray PickRay, render_commands *Commands)
{
    Gizmo->HotAxis = GIZMO_AXIS_NONE;
    game_mouse_input *Mouse = &Controls->Mouse;
    Gizmo->Mouse = Mouse;
    Gizmo->Rotate = Controls->Rotate;
    Gizmo->Scale = Controls->Scale;
    Gizmo->Commands = Commands;
    if (SelectedTransform)
    {
        Axis(Gizmo, Assets, PickRay, SelectedTransform);
    }
    if (!Mouse->Down) Gizmo->ActiveAxis = GIZMO_AXIS_NONE;
}
