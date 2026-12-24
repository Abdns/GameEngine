#include "Strings.h"
#include "Vulkan.h"
#include "RenderDescription.h"

struct render_pipeline
{
    pipline_state DefaultState;

    VkShaderEXT Vert;
    VkShaderEXT Frag;
};

enum compute_type
{
    Compute_SurfaceTrace = 0,
    Compute_SurfaceGather,
    Compute_SurfaceFilter,
    Compute_Count,
};

global_variable const char *ComputeShaderNames[] = { "surface_trace", "surface_gather", "surface_filter" };

static_assert(ArrayCount(ComputeShaderNames) == Compute_Count, "ComputeShaderNames must name every compute shader");

struct vulkan_pipelines
{
    render_pipeline Render[Pipeline_Count];
    VkShaderEXT     Compute[Compute_Count];
    uint64 ShaderWriteTime;
    uint64 NextShaderCheck;
};

internal file_data LoadShader(const char *name, const char *extension)
{
    char path[256];
    uint32 n = AppendString(path, ArrayCount(path), 0, "CompiledShaders/");
    n = AppendString(path, ArrayCount(path), n, name);
    AppendString(path, ArrayCount(path), n, extension);

    file_data code = Win32ReadEntireFile(path);
    if (!code.Data || code.Size < 20 || (code.Size & 3) || *(uint32 *)code.Data != 0x07230203)
    {
        DebugLog("[shaders] Invalid or missing SPIR-V in %s; keeping previous shaders.\n", path);
        Win32FreeFileMemory(code.Data);
        code = {};
    }

    return code;
}

internal VkShaderCreateInfoEXT ShaderCreateInfo(vulkan_resources *res, file_data code, VkShaderStageFlagBits stage, const char *entry, const VkPushConstantRange *pushRange)
{
    VkShaderCreateInfoEXT createInfo{};
    createInfo.sType                  = VK_STRUCTURE_TYPE_SHADER_CREATE_INFO_EXT;
    createInfo.stage                  = stage;
    createInfo.codeType               = VK_SHADER_CODE_TYPE_SPIRV_EXT;
    createInfo.codeSize               = code.Size;
    createInfo.pCode                  = code.Data;
    createInfo.pName                  = entry;
    createInfo.setLayoutCount         = 1;
    createInfo.pSetLayouts            = &res->Heap.Layout;
    createInfo.pushConstantRangeCount = 1;
    createInfo.pPushConstantRanges    = pushRange;

    return createInfo;
}

internal bool32 CreateShaders(vulkan_context *context, const char *name, uint32 count, const VkShaderCreateInfoEXT *createInfos, VkShaderEXT *shaders)
{
    VkResult result = context->CreateShadersEXT(context->device, count, createInfos, nullptr, shaders);
    if (result == VK_SUCCESS)
    {
        return true;
    }

    DebugLog("[shaders] Cannot create %s: VkResult=%d; keeping previous shaders.\n", name, (int)result);
    for (uint32 Index = 0; Index < count; ++Index)
    {
        if (shaders[Index]) context->DestroyShaderEXT(context->device, shaders[Index], nullptr);
        shaders[Index] = VK_NULL_HANDLE;
    }

    return false;
}

internal render_pipeline CreateRenderPipeline(vulkan_context *context, vulkan_resources *res, pipeline_type Type)
{
    render_pipeline pipeline = {};
    pipeline.DefaultState.CullMode   = Cull_None;
    pipeline.DefaultState.BlendMode  = (Type == Pipeline_UIRect) ? Blend_Alpha : Blend_Opaque;
    pipeline.DefaultState.DepthTest  = (Type == Pipeline_Surface);
    pipeline.DefaultState.DepthWrite = (Type == Pipeline_Surface);

    const char *shaderName = pipline_shader(Type);
    file_data   vert       = LoadShader(shaderName, ".vert.spv");
    file_data   frag       = LoadShader(shaderName, ".frag.spv");
    if (vert.Data && frag.Data)
    {
        VkPushConstantRange pushRange = ParamsPushRange();

        VkShaderCreateInfoEXT createInfos[2];
        createInfos[0] = ShaderCreateInfo(res, vert, VK_SHADER_STAGE_VERTEX_BIT, "VSMain", &pushRange);
        createInfos[1] = ShaderCreateInfo(res, frag, VK_SHADER_STAGE_FRAGMENT_BIT, "PSMain", &pushRange);
        createInfos[0].nextStage = VK_SHADER_STAGE_FRAGMENT_BIT;
        createInfos[0].flags     = VK_SHADER_CREATE_LINK_STAGE_BIT_EXT;
        createInfos[1].flags     = VK_SHADER_CREATE_LINK_STAGE_BIT_EXT;

        VkShaderEXT shaders[2] = {};
        CreateShaders(context, shaderName, 2, createInfos, shaders);
        pipeline.Vert = shaders[0];
        pipeline.Frag = shaders[1];
    }

    Win32FreeFileMemory(vert.Data);
    Win32FreeFileMemory(frag.Data);

    return pipeline;
}

internal VkShaderEXT CreateComputeShader(vulkan_context *context, vulkan_resources *res, compute_type Type)
{
    VkShaderEXT shader = VK_NULL_HANDLE;
    file_data   code   = LoadShader(ComputeShaderNames[Type], ".comp.spv");
    if (code.Data)
    {
        VkPushConstantRange   pushRange  = ParamsPushRange();
        VkShaderCreateInfoEXT createInfo = ShaderCreateInfo(res, code, VK_SHADER_STAGE_COMPUTE_BIT, "CSMain", &pushRange);
        CreateShaders(context, ComputeShaderNames[Type], 1, &createInfo, &shader);
    }

    Win32FreeFileMemory(code.Data);

    return shader;
}

internal uint64 ShaderWriteTime()
{
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if (!GetFileAttributesExA("CompiledShaders/shaders.ready", GetFileExInfoStandard, &Data)) return 0;
    return ((uint64)Data.ftLastWriteTime.dwHighDateTime << 32) | Data.ftLastWriteTime.dwLowDateTime;
}

internal void DestroyPipelines(vulkan_context *context, vulkan_pipelines *pipelines)
{
    for (uint32 typeIndex = 0; typeIndex < Pipeline_Count; ++typeIndex)
    {
        render_pipeline *pipeline = &pipelines->Render[typeIndex];
        if (pipeline->Vert) context->DestroyShaderEXT(context->device, pipeline->Vert, nullptr);
        if (pipeline->Frag) context->DestroyShaderEXT(context->device, pipeline->Frag, nullptr);
    }
    for (uint32 typeIndex = 0; typeIndex < Compute_Count; ++typeIndex)
    {
        if (pipelines->Compute[typeIndex]) context->DestroyShaderEXT(context->device, pipelines->Compute[typeIndex], nullptr);
    }
    *pipelines = {};
}

internal bool32 TryCreatePipelines(vulkan_context *context, vulkan_resources *res, vulkan_pipelines *Result)
{
    vulkan_pipelines pipelines = {};
    for (uint32 typeIndex = 0; typeIndex < Pipeline_Count; ++typeIndex)
    {
        render_pipeline *pipeline = &pipelines.Render[typeIndex];
        *pipeline = CreateRenderPipeline(context, res, (pipeline_type)typeIndex);
        if (!pipeline->Vert || !pipeline->Frag)
        {
            DestroyPipelines(context, &pipelines);
            return false;
        }
    }
    for (uint32 typeIndex = 0; typeIndex < Compute_Count; ++typeIndex)
    {
        pipelines.Compute[typeIndex] = CreateComputeShader(context, res, (compute_type)typeIndex);
        if (!pipelines.Compute[typeIndex])
        {
            DestroyPipelines(context, &pipelines);
            return false;
        }
    }
    pipelines.ShaderWriteTime = ShaderWriteTime();
    *Result = pipelines;
    return true;
}

internal vulkan_pipelines CreatePipelines(vulkan_context *context, vulkan_resources *res)
{
    vulkan_pipelines pipelines = {};
    bool32 Created = TryCreatePipelines(context, res, &pipelines);
    Assert(Created);
    return pipelines;
}

internal void ReloadShadersIfChanged(vulkan_context *context, vulkan_resources *res, vulkan_pipelines *pipelines)
{
#if ENGINE_INTERNAL
    uint64 Now = GetTickCount64();
    if (Now < pipelines->NextShaderCheck) return;
    pipelines->NextShaderCheck = Now + 250;

    // The build holds this file exclusively until every shader and the ready marker are published.
    HANDLE BuildGuard = CreateFileA("build.guard", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (BuildGuard == INVALID_HANDLE_VALUE) return;
    uint64 WriteTime = ShaderWriteTime();
    if (WriteTime && WriteTime != pipelines->ShaderWriteTime)
    {
        // Retry a rejected set only after the next successful shader build.
        pipelines->ShaderWriteTime = WriteTime;
        vulkan_pipelines Replacement = {};
        if (TryCreatePipelines(context, res, &Replacement))
        {
            VkResult Idle = vkDeviceWaitIdle(context->device);
            if (Idle == VK_SUCCESS)
            {
                DestroyPipelines(context, pipelines);
                *pipelines = Replacement;
                pipelines->NextShaderCheck = Now + 250;
                DebugLog("[shaders] Reloaded shader set.\n");
            }
            else
            {
                DestroyPipelines(context, &Replacement);
                DebugLog("[shaders] Cannot wait for GPU: VkResult=%d.\n", (int)Idle);
            }
        }
    }
    CloseHandle(BuildGuard);
#endif
}
