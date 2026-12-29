#pragma once

#include "Types.h"
#include "Intrinsics.h"
#include "EngineMath.h"
#include "Memory.h"
#include "PlatformAPI.h"
#include "EntityStorage.cpp"
#include "GameInput.cpp"

#define TRACK_INTERVAL 0.1f
#define MAX_TRACK_SAMPLES 1000
#define MAX_GHOSTS 16

struct track_sample
{
	real32    Time;
	transform Transform;
	real32    AnimationTime;
	real32    IdleWeight;
};

struct hero_track
{
	uint32       Count;
	uint32       Entity;
	track_sample Samples[MAX_TRACK_SAMPLES];
};

struct TimeLoop
{
	real32         Time;
	entity_storage Start;
	uint32         GhostCount;
	hero_track     Ghosts[MAX_GHOSTS];
	hero_track     Current;
};


internal void TakeSnapshot(entity_storage *storage, TimeLoop *loop)
{
	loop->Start = loop->Start = *storage;
	loop->Time = 0.0f;
}

internal void Replay(entity_storage* storage, TimeLoop* loop, uint32 HeroIndex)
{
	if (loop->Current.Count && loop->GhostCount < MAX_GHOSTS)
	{
		loop->Ghosts[loop->GhostCount++] = loop->Current;
	}

	*storage = loop->Start;
	loop->Current.Count = 0;
	loop->Time = 0.0f;

	for (uint32 GhostIndex = 0; GhostIndex < loop->GhostCount; ++GhostIndex)
	{
		hero_track* Track = &loop->Ghosts[GhostIndex];
		Track->Entity = CopyEntity(storage, HeroIndex);
		Assert(Track->Entity != ENTITY_STORAGE_NONE);
	}
}

internal void PlayGhosts(entity_storage* storage, TimeLoop* loop)
{
	for (uint32 GhostIndex = 0; GhostIndex < loop->GhostCount; ++GhostIndex)
	{
		hero_track* Track = &loop->Ghosts[GhostIndex];

		uint32 Next = 0;
		while (Next < Track->Count && Track->Samples[Next].Time <= loop->Time) 
		{
			++Next;
		}

		track_sample* A = &Track->Samples[Next > 0 ? Next - 1 : 0];
		track_sample* B = &Track->Samples[Next < Track->Count ? Next : Track->Count - 1];
		real32 T = (A != B) ? (loop->Time - A->Time) / (B->Time - A->Time) : 0.0f;
		real32 Late = Maximum(loop->Time - B->Time, 0.0f);

		entity* Ghost = GetEntity(storage, Track->Entity);
		Ghost->Transform = TransformLerp(A->Transform, B->Transform, T);
		Ghost->AnimationTime = A->AnimationTime + T * (B->AnimationTime - A->AnimationTime) + Late;
		Ghost->IdleWeight = Clamp01(A->IdleWeight + T * (B->IdleWeight - A->IdleWeight) + IDLE_BLEND_SPEED * Late);
	}
}

internal void Record(entity* Hero, TimeLoop* loop, game_time* Time)
{
	loop->Time += Time->Delta;

	hero_track* Track = &loop->Current;
	if (Track->Count < MAX_TRACK_SAMPLES && loop->Time >= Track->Count * TRACK_INTERVAL)
	{
		track_sample* Sample = &Track->Samples[Track->Count++];
		Sample->Time = loop->Time;
		Sample->Transform = Hero->Transform;
		Sample->AnimationTime = Hero->AnimationTime;
		Sample->IdleWeight = Hero->IdleWeight;
	}
}
