#include "Vulkan.h"

#define SURFACE_TEXEL_SIZE    0.05f
#define SURFACE_OBJECT_TEXELS 8192.0f
#define SURFACE_DISTANT_TEXEL 0.002f
#define SURFACE_SIDE_TEXELS   500.0f
#define SURFACE_BOUNCES       14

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

internal rectangle3 VertexBounds(const vertex *vertices, uint32 count)
{
    rectangle3 Box = { vertices[0].Position, vertices[0].Position };
    for (uint32 Index = 0; Index < count; ++Index)
    {
        for (uint32 Axis = 0; Axis < 3; ++Axis)
        {
            Box.Min.Elements[Axis] = Minimum(Box.Min.Elements[Axis], vertices[Index].Position.Elements[Axis]);
            Box.Max.Elements[Axis] = Maximum(Box.Max.Elements[Axis], vertices[Index].Position.Elements[Axis]);
        }
    }
    return Box;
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
    }
}

internal surface_projection ProjectSurface(const Matrix4 &Model, const rectangle3 &bounds, Vector3 camera, real32 coarser)
{
    Vector3        Columns[] = { Mat4Column(Model, 0), Mat4Column(Model, 1), Mat4Column(Model, 2) };
    Vector3        Scale     = Vector3(Length(Columns[0]), Length(Columns[1]), Length(Columns[2]));
    Vector3        Units     = bounds.Max - bounds.Min;
    Vector3        Size      = Vector3(Units.X * Scale.X, Units.Y * Scale.Y, Units.Z * Scale.Z);
    Vector3        Corner    = Mat4Transform(Model, bounds.Min, 1.0f);
    real32         Volume    = Dot(Columns[0], Cross(Columns[1], Columns[2]));
    real32         Area      = 2.0f * (Size.X * Size.Y + Size.Y * Size.Z + Size.Z * Size.X);

    surface_projection Result = {};
    Result.Center = Mat4Transform(Model, Rect3Center(bounds), 1.0f);
    Result.Radius = 0.5f * Length(Size);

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
    return Result;
}

internal bool32 PlaceSurfaces(surface_atlas *atlas)
{
    uint32 X = 0, RowHeight = 0;
    atlas->RowCount = 0;
    for (uint32 Tallest = SURFACE_ATLAS_SIZE; Tallest; Tallest -= 8)
    {
        for (uint32 Index = 0; Index < atlas->Scene.ObjectCount; ++Index)
        {
            surface_projection *Projection = &atlas->Scene.Projections[Index];
            for (uint32 Side = 0; Side < 6; ++Side)
            {
                uint32 Width  = (uint32)Projection->Size.Elements[(Side / 2 + 1) % 3] + 2;
                uint32 Height = (uint32)Projection->Size.Elements[(Side / 2 + 2) % 3] + 2;
                if (Height > Tallest || Height + 8 <= Tallest) continue;

                if (X + Width > SURFACE_ATLAS_SIZE)
                {
                    atlas->RowCount += RowHeight;
                    X = RowHeight = 0;
                }
                if (atlas->RowCount + Height > SURFACE_ATLAS_SIZE) return false;

                Projection->SideTexels[Side] = (atlas->RowCount + 1) * SURFACE_ATLAS_SIZE + X + 1;
                RowHeight = Maximum(RowHeight, Height);
                X += Width;
            }
        }
    }
    atlas->RowCount += RowHeight;
    return true;
}

template <typename value_type>
internal void AddHash(uint64 *hash, const value_type &value)
{
    const uint32 *Words = (const uint32 *)&value;
    for (uint32 Index = 0; Index < sizeof(value) / sizeof(uint32); ++Index) *hash = (*hash ^ Words[Index]) * 1099511628211ull;
}

internal void PrepareSurfaces(vulkan_resources *res, gpu_buffer *drawBuffer, frame_globals *globals, render_commands *commands, uint64 shaderTime)
{
    surface_atlas *atlas = &res->Surface;
    surface_scene *Scene = &atlas->Scene;
    *Scene      = {};
    Scene->Hits = atlas->Hits.Address;
    CollectSurfaces(res, commands);

    bool32 Placed = false;
    for (real32 Coarser = 1.0f; !Placed; Coarser *= 2.0f)
    {
        for (uint32 Index = 0; Index < Scene->ObjectCount; ++Index)
        {
            command_render_mesh *Command = atlas->Objects[Index];
            Scene->Projections[Index] = ProjectSurface(Command->Transform, res->Meshes[Command->MeshHandle].Bounds, globals->CameraPosition, Coarser);
        }
        Placed = PlaceSurfaces(atlas);
    }

    uint64 Hash = shaderTime;
    for (uint32 Index = 0; Index < Scene->ObjectCount; ++Index)
    {
        command_render_mesh      *Command    = atlas->Objects[Index];
        const surface_projection &Projection = Scene->Projections[Index];
        AddHash(&Hash, Command->MeshHandle);
        AddHash(&Hash, Command->Params.Color);
        AddHash(&Hash, Projection);

        Command->DrawParams = WriteDrawParams(res, drawBuffer, Command, Index + 1);
        if (Command->Params.Emission > 0.0f && Scene->LampCount < SURFACE_MAX_LAMPS)
        {
            Scene->Lamps[Scene->LampCount++] = { Projection.Center, Projection.Radius / SquareRoot(3.0f), Command->Params.Emission * Command->Params.Color.XYZ };
        }
    }
    AddHash(&Hash, Scene->Lamps);
    AddHash(&Hash, globals->LightDir);
    AddHash(&Hash, globals->LightColor);
    AddHash(&Hash, globals->SkyColor);

    atlas->Changed = Hash != atlas->Hash;
    atlas->Hash    = Hash;
    globals->Scene = BufferWrite(drawBuffer, Scene, sizeof(*Scene), 16).Gpu;
}

internal void SurfaceBarrier(VkCommandBuffer cmd)
{
    GpuBarrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                    VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

internal void DrawSurfaces(vulkan_context *context, vulkan_resources *res, render_pipeline *pipeline, VkCommandBuffer cmd)
{
    surface_atlas *atlas = &res->Surface;

    VkRenderingAttachmentInfo colors[SURFACE_TARGET_COUNT];
    for (uint32 Index = 0; Index < SURFACE_TARGET_COUNT; ++Index) colors[Index] = PassAttachment(atlas->Targets[Index].View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    VkRenderingAttachmentInfo depth = PassAttachment(atlas->Depth.View, VK_ATTACHMENT_LOAD_OP_CLEAR);
    depth.clearValue.depthStencil.depth = 1.0f;

    VkRenderingInfo rendering{};
    rendering.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea           = { {}, { SURFACE_ATLAS_SIZE, SURFACE_ATLAS_SIZE } };
    rendering.layerCount           = 1;
    rendering.colorAttachmentCount = SURFACE_TARGET_COUNT;
    rendering.pColorAttachments    = colors;
    rendering.pDepthAttachment     = &depth;

    SetViewport(cmd, { SURFACE_ATLAS_SIZE, SURFACE_ATLAS_SIZE });
    vkCmdBeginRendering(cmd, &rendering);
    BindPipelineState(context, cmd, pipeline);
    for (uint32 Index = 0; Index < atlas->Scene.ObjectCount; ++Index)
    {
        command_render_mesh *Command = atlas->Objects[Index];
        BindParams(cmd, res->PipelineLayout, Command->DrawParams);
        vkCmdDraw(cmd, res->Meshes[Command->MeshHandle].IndexCount, 3, 0, 0);
    }
    vkCmdEndRendering(cmd);
    SetViewport(cmd, context->swapchainExtent);
    SurfaceBarrier(cmd);
}

internal void RunSurfacePass(vulkan_context *context, vulkan_resources *res, gpu_buffer *drawBuffer, VkShaderEXT shader, uint32 layers, surface_pass pass, VkCommandBuffer cmd)
{
    VkShaderStageFlagBits stage = VK_SHADER_STAGE_COMPUTE_BIT;
    context->CmdBindShadersEXT(cmd, 1, &stage, &shader);
    PushDrawParams(cmd, res, drawBuffer, pass);
    vkCmdDispatch(cmd, SURFACE_ATLAS_SIZE / 8, Minimum(res->Surface.RowCount / 8 + 1, SURFACE_ATLAS_SIZE / 8), layers);
    SurfaceBarrier(cmd);
}

internal void RenderSurfaceLight(vulkan_context *context, vulkan_resources *res, gpu_buffer *drawBuffer, vulkan_pipelines *pipelines, VkCommandBuffer cmd)
{
    surface_atlas *atlas = &res->Surface;
    if (!atlas->Scene.ObjectCount || !atlas->Changed) return;

    VkShaderEXT Trace  = pipelines->Compute[Compute_SurfaceTrace];
    VkShaderEXT Gather = pipelines->Compute[Compute_SurfaceGather];
    VkShaderEXT Filter = pipelines->Compute[Compute_SurfaceFilter];

    SurfaceBarrier(cmd);
    CmdClearImage(cmd, atlas->Images[SURFACE_IMAGE_BOUNCED].Image);
    DrawSurfaces(context, res, &pipelines->Render[Pipeline_Surface], cmd);

    RunSurfacePass(context, res, drawBuffer, Trace, SURFACE_RAY_COUNT, {}, cmd);
    for (uint32 Bounce = 0; Bounce < SURFACE_BOUNCES; Bounce += 2)
    {
        RunSurfacePass(context, res, drawBuffer, Gather, 1, { SURFACE_IMAGE_BOUNCED, SURFACE_IMAGE_LIGHT }, cmd);
        RunSurfacePass(context, res, drawBuffer, Gather, 1, { SURFACE_IMAGE_LIGHT, SURFACE_IMAGE_BOUNCED }, cmd);
    }

    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_GATHERED, SURFACE_IMAGE_BOUNCED, 4 }, cmd);
    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_BOUNCED, SURFACE_IMAGE_GATHERED, 2 }, cmd);
    RunSurfacePass(context, res, drawBuffer, Filter, 1, { SURFACE_IMAGE_GATHERED, SURFACE_IMAGE_LIGHT, 1 }, cmd);
}
