#pragma once

#include "Types.h"
#include "Intrinsics.h"
#include "EngineMath.h"
#include "Memory.h"
#include "PlatformAPI.h"
#include "EntityStorage.cpp"

#define MAX_REWIND_FRAMES 100
#define MAX_SNAPS (MAX_REWIND_FRAMES * MAX_ENTITIES)

struct entitySnapshot
{
	uint32 Id;
	transform Transform;
};

struct snapshots
{
	uint32 Count;
	entitySnapshot Snapshots[MAX_SNAPS];
};

internal void TakeSnapshot(entity_storage *storage, snapshots *snaps)
{
	uint32 SnapIndex = snaps->Count++;

	if (snaps->Count <= MAX_SNAPS)
	{
		for (uint32 EntityIndex = 0; EntityIndex < storage->Count; EntityIndex++)
		{
			uint32 EntityInSnap = EntityIndex * SnapIndex;

			ZeroStruct(snaps->Snapshots[EntityInSnap]);
			entitySnapshot *snap = &snaps->Snapshots[EntityInSnap];

			entity *entity = &storage->Entities[EntityIndex];

			snap->Id = entity->Id;
			snap->Transform = entity->Transform;
		}

	}
}