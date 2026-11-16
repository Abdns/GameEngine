#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "AssetStore.cpp"
#include "EntityStorage.cpp"
#include "Camera.cpp"

struct ray
{
    Vector3 Origin;
    Vector3 Direction;
};

inline ray RayFromScreen(Vector2 MousePosition, Vector2 ViewportSize, real32 FovYRadians, Vector3 CameraPosition, camera_basis Basis)
{
    real32 NdcX = 2.0f * (MousePosition.X + 0.5f) / ViewportSize.X - 1.0f;
    real32 NdcY = 1.0f - 2.0f * (MousePosition.Y + 0.5f) / ViewportSize.Y;

    real32 PlaneHalfHeight = tanf(FovYRadians * 0.5f);
    real32 Aspect = ViewportSize.X / ViewportSize.Y;

    ray Ray;
    Ray.Origin = CameraPosition;
    Ray.Direction = Normalize(Basis.Right * (NdcX * PlaneHalfHeight * Aspect) + Basis.Up * (NdcY * PlaneHalfHeight) + Basis.Forward);

    return Ray;
}

internal ray CameraRayFromScreen(camera* Camera, Vector2 MousePosition, Vector2 ViewportSize)
{
    camera_basis Basis = GetCameraBasis(Camera);

    return RayFromScreen(MousePosition, ViewportSize, Camera->FovY, Camera->Position, Basis);
}

internal bool32 RayIntersectsAABB(ray Ray, Vector3 BoxMin, Vector3 BoxMax, real32* OutDistance)
{
    real32 EnterDistance = 0.0f;
    real32 ExitDistance = REAL32_LARGE;

    for (int Axis = 0; Axis < 3; ++Axis)
    {
        real32 Direction = Ray.Direction.Elements[Axis];
        real32 Origin = Ray.Origin.Elements[Axis];

        if (Abs(Direction) < Epsilon32)
        {
            if (Origin < BoxMin.Elements[Axis] || Origin > BoxMax.Elements[Axis])
            {
                return false;
            }
        }
        else
        {
            real32 InvDirection = 1.0f / Direction;
            real32 StepToMin = (BoxMin.Elements[Axis] - Origin) * InvDirection;
            real32 StepToMax = (BoxMax.Elements[Axis] - Origin) * InvDirection;

            real32 StepToEnter = Minimum(StepToMin, StepToMax);
            real32 StepToExit = Maximum(StepToMin, StepToMax);

            EnterDistance = Maximum(EnterDistance, StepToEnter);
            ExitDistance = Minimum(ExitDistance, StepToExit);

            if (EnterDistance > ExitDistance)
            {
                return false;
            }
        }
    }

    *OutDistance = EnterDistance;
    return true;
}

internal bool32 RayIntersectsTriangle(ray Ray, Vector3 A, Vector3 B, Vector3 C, real32* OutDistance)
{
    Vector3 AB = B - A;
    Vector3 AC = C - A;
    Vector3 PVec = Cross(Ray.Direction, AC);
    real32  Det = Dot(AB, PVec);

    if (Abs(Det) < Epsilon32)
    {
        return false;
    }

    real32 InvDet = 1.0f / Det;

    Vector3 TVec = Ray.Origin - A;
    real32  U = Dot(TVec, PVec) * InvDet;
    if (U < 0.0f || U > 1.0f)
    {
        return false;
    }

    Vector3 QVec = Cross(TVec, AB);
    real32  V = Dot(Ray.Direction, QVec) * InvDet;
    if (V < 0.0f || U + V > 1.0f)
    {
        return false;
    }

    real32 Distance = Dot(AC, QVec) * InvDet;
    if (Distance < 0.0f)
    {
        return false;
    }

    *OutDistance = Distance;

    return true;
}

internal bool32 RayIntersectsMesh(loaded_mesh* Mesh, ray LocalRay, real32* OutDistance)
{
    real32 BoxDistance;
    if (!RayIntersectsAABB(LocalRay, Mesh->BoundsMin, Mesh->BoundsMax, &BoxDistance))
    {
        return false;
    }

    bool32 Hit = false;
    real32 BestDistance = REAL32_LARGE;

    for (uint32 Index = 0; Index + 3 <= Mesh->IndexCount; Index += 3)
    {
        Vector3 A = EngaVertexPosition(&Mesh->Vertices[Mesh->Indices[Index + 0]]);
        Vector3 B = EngaVertexPosition(&Mesh->Vertices[Mesh->Indices[Index + 1]]);
        Vector3 C = EngaVertexPosition(&Mesh->Vertices[Mesh->Indices[Index + 2]]);

        real32 Distance;
        if (RayIntersectsTriangle(LocalRay, A, B, C, &Distance) && Distance < BestDistance)
        {
            BestDistance = Distance;
            Hit = true;
        }
    }

    if (Hit)
    {
        *OutDistance = BestDistance;
    }

    return Hit;
}

internal uint32 PickEntity(ray PickRay, entity_storage* Storage, asset_store* Assets, real32* HitDistance = 0)
{
    uint32 Selected = ENTITY_STORAGE_NONE;
    real32 BestDistance = REAL32_LARGE;
    for (uint32 Index = 1; Index < Storage->Count; ++Index)
    {
        entity* Entity = &Storage->Entities[Index];
        if (!(Entity->Flags & EntityFlag_Visible) || Entity->MeshHandle >= Assets->MeshCount) continue;

        transform Transform = Entity->Transform;
        ray LocalRay;
        LocalRay.Origin = QuatInverseRotate(Transform.Orientation, PickRay.Origin - Transform.Position);
        LocalRay.Direction = QuatInverseRotate(Transform.Orientation, PickRay.Direction);
        if (Abs(Transform.Scale.X) < Epsilon32 || Abs(Transform.Scale.Y) < Epsilon32 || Abs(Transform.Scale.Z) < Epsilon32) continue;
        for (uint32 Axis = 0; Axis < 3; ++Axis)
        {
            LocalRay.Origin.Elements[Axis] /= Transform.Scale.Elements[Axis];
            LocalRay.Direction.Elements[Axis] /= Transform.Scale.Elements[Axis];
        }
        // Keep the direction unnormalised so hit distances stay comparable between objects.
        real32 Distance;
        if (RayIntersectsMesh(&Assets->Meshes[Entity->MeshHandle], LocalRay, &Distance) && Distance < BestDistance)
        {
            BestDistance = Distance;
            Selected = Entity->StorageIndex;
        }
    }

    if (HitDistance && Selected != ENTITY_STORAGE_NONE)
    {
        *HitDistance = BestDistance;
    }

    return Selected;
}