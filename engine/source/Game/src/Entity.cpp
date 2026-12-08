#pragma once

#include "Types.h"
#include "EngineMath.h"
#include "RenderDescription.h"
#define ENTITY_STORAGE_NONE 0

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
    uint32      BaseStorageIndex;

    entity_type Type;
    uint32      Flags;

    transform   Pose;

    uint32      MeshHandle;
    material_params Params;

    uint32      AnimationHandle;
    real32      AnimationTime;

};

union entity_reference
{
    entity *Ptr;
    uint32      Index;
};

internal Matrix4 EntityRenderTransform(entity *Entity)
{
    return Mat4FromTransform(Entity->Pose);
}
