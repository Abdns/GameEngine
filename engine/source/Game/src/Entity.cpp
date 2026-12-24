#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "RenderDescription.h"

#define ENTITY_STORAGE_NONE 0
#define ENTITY_MAX_NAME 32
#define IDLE_BLEND_SPEED 6.0f

#define ENTITY_TYPES(X) \
    X(Null)             \
    X(Floor)            \
    X(Prop)             \
    X(Player)

#define ENTITY_TYPE_ENUM(Name) Entity_##Name,
enum entity_type
{
    ENTITY_TYPES(ENTITY_TYPE_ENUM)
};
#undef ENTITY_TYPE_ENUM

#define ENTITY_TYPE_NAME(Name) #Name,
global_variable const char* EntityTypeNames[] =
{
    ENTITY_TYPES(ENTITY_TYPE_NAME)
};
#undef ENTITY_TYPE_NAME

enum entity_flag
{
    EntityFlag_Visible   = 0x1,
};


struct entity
{
    uint32      Id;
    uint32      StorageIndex;

    entity_type Type;
    uint32      Flags;

    transform   Transform;

    uint32      MeshHandle;
    material_params MaterialParams;

    uint32      AnimationHandle;
    uint32      IdleAnimationHandle;
    real32      AnimationTime;
    real32      IdleWeight;

    char        Name[ENTITY_MAX_NAME];
};
