#include "Vulkan.h"

#define SURFACE_TEXEL_SIZE    0.05f
#define SURFACE_OBJECT_TEXELS 8192.0f
#define SURFACE_DISTANT_TEXEL 0.002f
#define SURFACE_SIDE_TEXELS   500.0f
#define SURFACE_UNWRAP_DETAIL 1.5f
#define SURFACE_BOUNCE_PAIRS  7

internal void CreateSurfaceAtlas(vulkan_context *context, vulkan_resources *res, VkCommandBuffer cmd)
{
    surface_atlas *atlas = &res->Surface;
    VkExtent2D     size  = { SURFACE_ATLAS_SIZE, SURFACE_ATLAS_SIZE };

    atlas->Depth      = CreateDepthTarget(context, size, cmd);
    atlas->Targets[0] = CreateRenderTarget(context, &res->Heap, TEXTURE_SLOT_SURFACE_POSITION, VK_FORMAT_R32G32B32A32_SFLOAT, size, cmd);
    atlas->Targets[1] = CreateRenderTarget(context, &res->Heap, TEXTURE_SLOT_SURFACE_NORMAL,   VK_FORMAT_R16G16B16A16_SFLOAT, size, cmd);
    atlas->Targets[2] = CreateRenderTarget(context, &res->Heap, TEXTURE_SLOT_SURFACE_COLOR,    VK_FORMAT_R16G16B16A16_SFLOAT, size, cmd);
    atlas->Targets[3] = CreateRenderTarget(context, &res->Heap, TEXTURE_SLOT_SURFACE_HEIGHT,   VK_FORMAT_R16G16B16A16_SFLOAT, size, cmd);

    for (uint32 Index = 0; Index < SURFACE_IMAGE_COUNT; ++Index)
    {
        atlas->Images[Index] = CreateImage(context, Image_Storage, VK_FORMAT_R16G16B16A16_SFLOAT, size.width, size.height, 1, 1);
        CmdImageToGeneral(cmd, atlas->Images[Index].Image, VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0);
        WriteHeapImage(context, &res->Heap, BINDING_SURFACE_IMAGES, Index, atlas->Images[Index].View);
    }
    WriteHeapImage(context, &res->Heap, BINDING_TEXTURES, TEXTURE_SLOT_SURFACE_LIGHT, atlas->Images[SURFACE_IMAGE_LIGHT].View);

    atlas->Hits = CreateBuffer(context, Buffer_GpuOnly, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, SURFACE_RAY_COUNT * SURFACE_ATLAS_SIZE * SURFACE_ATLAS_SIZE * sizeof(uint32));
}

internal void CollectSurfaces(vulkan_resources *res, render_commands *commands)
{
    surface_atlas *atlas = &res->Surface;
    for (uint32 Index = 0; Index < commands->CommandCounts[Render_Mesh] && atlas->Scene.ObjectCount < SURFACE_MAX_OBJECTS; ++Index)
    {
        command_render_mesh *Command  = commands->MeshCommands[Index].Command;
        const Matrix4       &Model    = Command->Transform;
        const material      *Material = &res->Materials[Command->Params.MatIndex];
        bool32               Flat     = Dot(Mat4Column(Model, 0), Cross(Mat4Column(Model, 1), Mat4Column(Model, 2))) == 0.0f;
        if (Material->Pipeline != Pipeline_Lit || Material->Queue != Queue_Opaque || Command->PosedVertices || Flat) continue;

        atlas->Objects[atlas->Scene.ObjectCount++] = Command;
        Command->Surface = atlas->Scene.ObjectCount;
    }
}

internal Vector3 WorldSize(const Matrix4 &Model, const rectangle3 &bounds)
{
    Vector3 Units = bounds.Max - bounds.Min;
    return Vector3(Units.X * Length(Mat4Column(Model, 0)), Units.Y * Length(Mat4Column(Model, 1)), Units.Z * Length(Mat4Column(Model, 2)));
}

internal surface_projection ProjectSurface(const Matrix4 &Model, const gpu_mesh &mesh, Vector3 camera, real32 coarser)
{
    Vector3        Columns[] = { Mat4Column(Model, 0), Mat4Column(Model, 1), Mat4Column(Model, 2) };
    Vector3        Scale     = Vector3(Length(Columns[0]), Length(Columns[1]), Length(Columns[2]));
    Vector3        Size      = WorldSize(Model, mesh.Bounds);
    Vector3        Corner    = Mat4Transform(Model, mesh.Bounds.Min, 1.0f);
    real32         Volume    = Dot(Columns[0], Cross(Columns[1], Columns[2]));
    real32         Area      = 2.0f * (Size.X * Size.Y + Size.Y * Size.Z + Size.Z * Size.X);

    surface_projection Result = {};
    Result.Center = Mat4Transform(Model, Rect3Center(mesh.Bounds), 1.0f);
    Result.Radius = Minimum(0.5f * Length(Size), mesh.Radius * Maximum(Scale.X, Maximum(Scale.Y, Scale.Z)) + 0.0001f);

    real32 Texel = coarser * Clamp(0.001f, SquareRoot(Area / SURFACE_OBJECT_TEXELS), SURFACE_TEXEL_SIZE);
    while (Texel < SURFACE_DISTANT_TEXEL * (Length(Result.Center - camera) - Result.Radius)) Texel *= 2.0f;
    Result.TexelSize = Maximum(Texel, Maximum(Size.X, Maximum(Size.Y, Size.Z)) / SURFACE_SIDE_TEXELS);

    for (uint32 Axis = 0; Axis < 3; ++Axis)
    {
        real32  Meters = Maximum(Size.Elements[Axis], Result.TexelSize);
        real32  Texels = (real32)RoundReal32ToUInt32(Meters / Result.TexelSize);
        Vector3 Row    = Cross(Columns[(Axis + 1) % 3], Columns[(Axis + 2) % 3]) * (Texels * Scale.Elements[Axis] / (Meters * Volume));
        Result.Size.Elements[Axis] = Texels;
        Result.WorldToTexel[Axis]  = Vector4(Row.X, Row.Y, Row.Z, -Dot(Row, Corner));
    }
    Result.UnwrapTexels = (real32)(uint32)Minimum(SURFACE_UNWRAP_DETAIL * mesh.UnwrapSize * Maximum(Scale.X, Maximum(Scale.Y, Scale.Z)) / Result.TexelSize, SURFACE_SIDE_TEXELS);
    return Result;
}

internal void HideSides(surface_atlas *atlas, const gpu_mesh *meshes, Vector3 camera)
{
    surface_scene *Scene = &atlas->Scene;
    rectangle3     Room  = { camera, camera };
    for (uint32 Index = 0; Index < Scene->ObjectCount; ++Index)
    {
        const Matrix4    &Model  = atlas->Objects[Index]->Transform;
        const rectangle3 &Bounds = meshes[atlas->Objects[Index]->MeshHandle].Bounds;
        Vector3           Half   = 0.5f * (Bounds.Max - Bounds.Min);
        for (uint32 Axis = 0; Axis < 3; ++Axis)
        {
            real32 Center = Scene->Projections[Index].Center.Elements[Axis];
            real32 Reach  = Abs(Model.Elements[0][Axis]) * Half.X + Abs(Model.Elements[1][Axis]) * Half.Y + Abs(Model.Elements[2][Axis]) * Half.Z;
            Room.Min.Elements[Axis] = Minimum(Room.Min.Elements[Axis], Center - Reach);
            Room.Max.Elements[Axis] = Maximum(Room.Max.Elements[Axis], Center + Reach);
        }
    }

    Vector3 Middle = Rect3Center(Room);
    Vector3 Half   = 0.5f * (Room.Max - Room.Min);
    for (uint32 Index = 0; Index < Scene->ObjectCount * 3; ++Index)
    {
        surface_projection *Projection = &Scene->Projections[Index / 3];
        uint32  Axis   = Index % 3;
        Vector4 Row    = Projection->WorldToTexel[Axis];
        real32  Center = Dot(Row.XYZ, Middle) + Row.W;
        real32  Reach  = Abs(Row.X) * Half.X + Abs(Row.Y) * Half.Y + Abs(Row.Z) * Half.Z;
        if (Center + Reach < Projection->Size.Elements[Axis] + 0.25f) Projection->HiddenSides |= 1u << (Axis * 2);
        if (Center - Reach > -0.25f)                                  Projection->HiddenSides |= 2u << (Axis * 2);
    }
}

internal bool32 PlaceSurfaces(surface_scene *scene)
{
    uint32 X = 0, Y = 0, RowHeight = 0;
    for (uint32 Tallest = SURFACE_ATLAS_SIZE; Tallest; Tallest -= 8)
    {
        for (uint32 Index = 0; Index < scene->ObjectCount; ++Index)
        {
            surface_projection *Projection = &scene->Projections[Index];
            for (uint32 Side = 0; Side < SURFACE_SIDE_COUNT; ++Side)
            {
                bool32 Unwrap = Side == SURFACE_UNWRAP_SIDE;
                uint32 Width  = (uint32)(Unwrap ? Projection->UnwrapTexels : Projection->Size.Elements[(Side / 2 + 1) % 3]) + 2;
                uint32 Height = (uint32)(Unwrap ? Projection->UnwrapTexels : Projection->Size.Elements[(Side / 2 + 2) % 3]) + 2;
                if (Height > Tallest || Height + 8 <= Tallest) continue;

                if (X + Width > SURFACE_ATLAS_SIZE)
                {
                    Y += RowHeight;
                    X = RowHeight = 0;
                }
                if (Y + Height > SURFACE_ATLAS_SIZE) return false;

                Projection->SideTexels[Side] = (Y + 1) * SURFACE_ATLAS_SIZE + X + 1;
                RowHeight = Maximum(RowHeight, Height);
                X += Width;
            }
        }
    }
    return true;
}

template <typename value_type>
internal void AddHash(uint64 *hash, const value_type &value)
{
    const uint32 *Words = (const uint32 *)&value;
    for (uint32 Index = 0; Index < sizeof(value) / sizeof(uint32); ++Index) *hash = (*hash ^ Words[Index]) * 1099511628211ull;
}

internal bool32 PrepareSurfaces(vulkan_resources *res, gpu_buffer *drawBuffer, frame_globals *globals, render_commands *commands, uint64 shaderTime)
{
    surface_atlas *atlas = &res->Surface;
    surface_scene *Scene = &atlas->Scene;
    *Scene      = {};
    Scene->Hits = atlas->Hits.Address;
    CollectSurfaces(res, commands);

    Vector3 Camera = globals->CameraPosition;
    bool32  Placed = false;
    for (real32 Coarser = 1.0f; !Placed; Coarser *= 2.0f)
    {
        for (uint32 Index = 0; Index < Scene->ObjectCount; ++Index)
        {
            command_render_mesh *Command = atlas->Objects[Index];
            Scene->Projections[Index] = ProjectSurface(Command->Transform, res->Meshes[Command->MeshHandle], Camera, Coarser);
        }
        Placed = PlaceSurfaces(Scene);
    }
    HideSides(atlas, res->Meshes, Camera);

    uint64 Hash         = shaderTime;
    uint64 TraceHash    = shaderTime;
    uint32 MovedCount   = 0;
    atlas->MovedSurface = 0;
    for (uint32 Index = 0; Index < Scene->ObjectCount; ++Index)
    {
        command_render_mesh      *Command    = atlas->Objects[Index];
        const surface_projection &Projection = Scene->Projections[Index];
        uint64                    PlaceHash  = 0;
        AddHash(&PlaceHash, Command->MeshHandle);
        AddHash(&PlaceHash, Projection);
        AddHash(&Hash, PlaceHash);
        AddHash(&Hash, Command->Params.Color);
        if (PlaceHash != atlas->PlaceHashes[Index])
        {
            atlas->PlaceHashes[Index] = PlaceHash;
            atlas->MovedSurface       = Index + 1;
            ++MovedCount;
        }

        if (Command->Params.Emission > 0.0f && Scene->LampCount < SURFACE_MAX_LAMPS)
        {
            Scene->Lamps[Scene->LampCount++] = { Projection.Center, Length(WorldSize(Command->Transform, res->Meshes[Command->MeshHandle].Bounds)) / SquareRoot(12.0f), Command->Params.Emission * Command->Params.Color.XYZ };
        }
    }
    AddHash(&TraceHash, Scene->ObjectCount);
    AddHash(&TraceHash, Scene->Lamps);
    AddHash(&TraceHash, globals->LightDir);
    AddHash(&TraceHash, globals->LightColor);
    AddHash(&Hash, TraceHash);
    AddHash(&Hash, globals->SkyColor);

    globals->Scene = BufferWrite(drawBuffer, Scene, sizeof(*Scene), 16).Gpu;

    bool32 Changed = Hash != atlas->Hash;
    atlas->TraceAll  = TraceHash != atlas->TraceHash || MovedCount > 1;
    atlas->Hash      = Hash;
    atlas->TraceHash = TraceHash;
    return Changed;
}

internal void SurfaceBarrier(VkCommandBuffer cmd)
{
    GpuBarrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

internal void DrawSurfaces(vulkan_context *context, vulkan_resources *res, gpu_buffer *drawBuffer, render_pipeline *pipeline, VkCommandBuffer cmd)
{
    surface_atlas *atlas = &res->Surface;

    VkRenderingAttachmentInfo colors[SURFACE_TARGET_COUNT];
    for (uint32 Index = 0; Index < SURFACE_TARGET_COUNT; ++Index) colors[Index] = PassAttachment(atlas->Targets[Index].View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    VkRenderingAttachmentInfo depth = PassAttachment(atlas->Depth.View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    depth.clearValue.depthStencil.depth = 1.0f;

    BeginRendering({ SURFACE_ATLAS_SIZE, SURFACE_ATLAS_SIZE }, SURFACE_TARGET_COUNT, colors, &depth, cmd);
    BindPipelineState(context, cmd, pipeline);
    for (uint32 Index = 0; Index < atlas->Scene.ObjectCount; ++Index)
    {
        command_render_mesh *Command = atlas->Objects[Index];
        BindParams(cmd, res->PipelineLayout, WriteDrawParams(res, drawBuffer, Command));
        vkCmdDraw(cmd, res->Meshes[Command->MeshHandle].IndexCount, atlas->Scene.Projections[Index].UnwrapTexels > 0.0f ? 3 + SURFACE_LIGHT_DRAWS : 3, 0, 0);
    }
    vkCmdEndRendering(cmd);
    SurfaceBarrier(cmd);
}

internal void RunSurfacePass(vulkan_context *context, vulkan_resources *res, gpu_buffer *drawBuffer, VkShaderEXT shader, uint32 layers, surface_pass pass, VkCommandBuffer cmd)
{
    VkShaderStageFlagBits stage = VK_SHADER_STAGE_COMPUTE_BIT;
    context->CmdBindShadersEXT(cmd, 1, &stage, &shader);
    PushDrawParams(cmd, res, drawBuffer, pass);
    vkCmdDispatch(cmd, SURFACE_ATLAS_SIZE / 8, SURFACE_ATLAS_SIZE / 8, layers);
    SurfaceBarrier(cmd);
}

internal void RenderSurfaceLight(vulkan_context *context, vulkan_resources *res, gpu_buffer *drawBuffer, vulkan_pipelines *pipelines, VkCommandBuffer cmd)
{
    VkShaderEXT Trace  = pipelines->Compute[Compute_SurfaceTrace];
    VkShaderEXT Gather = pipelines->Compute[Compute_SurfaceGather];
    VkShaderEXT Filter = pipelines->Compute[Compute_SurfaceFilter];

    SurfaceBarrier(cmd);
    CmdClearImage(cmd, res->Surface.Images[SURFACE_IMAGE_SCRATCH].Image);
    DrawSurfaces(context, res, drawBuffer, &pipelines->Render[Pipeline_Surface], cmd);

    if (res->Surface.TraceAll || res->Surface.MovedSurface)
    {
        RunSurfacePass(context, res, drawBuffer, Trace, SURFACE_RAY_COUNT, { 0, 0, 0, 0, res->Surface.TraceAll ? 0 : res->Surface.MovedSurface }, cmd);
    }
    for (uint32 Pair = 1; Pair <= SURFACE_BOUNCE_PAIRS; ++Pair)
    {
        RunSurfacePass(context, res, drawBuffer, Gather, 1, { SURFACE_IMAGE_SCRATCH, SURFACE_IMAGE_LIGHT }, cmd);
        RunSurfacePass(context, res, drawBuffer, Gather, 1, { SURFACE_IMAGE_LIGHT, SURFACE_IMAGE_SCRATCH, 0, Pair == SURFACE_BOUNCE_PAIRS }, cmd);
    }

    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_SCRATCH, SURFACE_IMAGE_LIGHT, 4 }, cmd);
    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_LIGHT, SURFACE_IMAGE_SCRATCH, 2 }, cmd);
    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_SCRATCH, SURFACE_IMAGE_LIGHT, 1 }, cmd);
}
