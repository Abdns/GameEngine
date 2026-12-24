#include "Vulkan.h"

#define PIPELINE_TOPOLOGY     VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
#define PIPELINE_FRONT_FACE   VK_FRONT_FACE_CLOCKWISE

struct vulkan_frame
{
    VkCommandBuffer Cmd;
    gpu_buffer_slice Globals;
    uint32          ImageIndex;
    uint32          Slot;
    bool32          Ready;
    bool32          NeedsResize;
};

internal VkCullModeFlags ToVulkanCullMode(cull_mode mode)
{
    switch (mode)
    {
        case Cull_Back:  return VK_CULL_MODE_BACK_BIT;
        case Cull_Front: return VK_CULL_MODE_FRONT_BIT;
        case Cull_None:  return VK_CULL_MODE_NONE;
    }

    return VK_CULL_MODE_NONE;
}

internal void ApplyRenderState(vulkan_context *context, VkCommandBuffer cmd, pipline_state *state)
{
    VkBool32 blend = (state->BlendMode == Blend_Alpha) ? VK_TRUE : VK_FALSE;

    vkCmdSetCullMode(cmd, ToVulkanCullMode(state->CullMode));
    vkCmdSetDepthTestEnable(cmd, state->DepthTest ? VK_TRUE : VK_FALSE);
    vkCmdSetDepthWriteEnable(cmd, state->DepthWrite ? VK_TRUE : VK_FALSE);
    for (uint32 Target = 0; Target < SURFACE_TARGET_COUNT; ++Target) context->CmdSetColorBlendEnableEXT(cmd, Target, 1, &blend);
}

internal void ApplyFixedState(vulkan_context *context, VkCommandBuffer cmd)
{
    context->CmdSetVertexInputEXT(cmd, 0, nullptr, 0, nullptr);

    vkCmdSetPrimitiveTopology(cmd, PIPELINE_TOPOLOGY);
    vkCmdSetPrimitiveRestartEnable(cmd, VK_FALSE);
    vkCmdSetFrontFace(cmd, PIPELINE_FRONT_FACE);
    vkCmdSetRasterizerDiscardEnable(cmd, VK_FALSE);
    vkCmdSetDepthCompareOp(cmd, VK_COMPARE_OP_LESS_OR_EQUAL);
    vkCmdSetDepthBiasEnable(cmd, VK_FALSE);
    vkCmdSetDepthBoundsTestEnable(cmd, VK_FALSE);
    vkCmdSetStencilTestEnable(cmd, VK_FALSE);

    context->CmdSetPolygonModeEXT(cmd, VK_POLYGON_MODE_FILL);
    context->CmdSetDepthClampEnableEXT(cmd, VK_FALSE);
    context->CmdSetLogicOpEnableEXT(cmd, VK_FALSE);
    context->CmdSetRasterizationSamplesEXT(cmd, VK_SAMPLE_COUNT_1_BIT);
    context->CmdSetAlphaToCoverageEnableEXT(cmd, VK_FALSE);

    VkSampleMask sampleMask = 0xFFFFFFFF;
    context->CmdSetSampleMaskEXT(cmd, VK_SAMPLE_COUNT_1_BIT, &sampleMask);

    VkColorComponentFlags writeMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    for (uint32 Target = 0; Target < SURFACE_TARGET_COUNT; ++Target) context->CmdSetColorWriteMaskEXT(cmd, Target, 1, &writeMask);

    VkColorBlendEquationEXT blendEquation{};
    blendEquation.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blendEquation.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendEquation.colorBlendOp        = VK_BLEND_OP_ADD;
    blendEquation.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blendEquation.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    blendEquation.alphaBlendOp        = VK_BLEND_OP_ADD;

    for (uint32 Target = 0; Target < SURFACE_TARGET_COUNT; ++Target) context->CmdSetColorBlendEquationEXT(cmd, Target, 1, &blendEquation);
}

internal void BindParams(VkCommandBuffer cmd, VkPipelineLayout layout, VkDeviceAddress address)
{
    vkCmdPushConstants(cmd, layout, PIPELINE_PUSH_STAGES, (uint32)offsetof(push_constants, ParamsPtr), (uint32)sizeof(address), &address);
}

internal void BindGlobals(VkCommandBuffer cmd, VkPipelineLayout layout, VkDeviceAddress address)
{
    vkCmdPushConstants(cmd, layout, PIPELINE_PUSH_STAGES, (uint32)offsetof(push_constants, GlobalsPtr), (uint32)sizeof(address), &address);
}

template <typename params_type>
internal void PushDrawParams(VkCommandBuffer cmd, vulkan_resources *res, gpu_buffer *drawBuffer, const params_type &params)
{
    gpu_buffer_slice slice = BufferWrite(drawBuffer, &params, sizeof(params), 16);
    BindParams(cmd, res->PipelineLayout, slice.Gpu);
}

internal VkDeviceAddress WriteDrawParams(vulkan_resources *res, gpu_buffer *drawBuffer, const command_render_mesh *command, uint32 surface)
{
    const gpu_mesh *mesh = &res->Meshes[command->MeshHandle];

    draw_params params = {};
    params.Model        = command->Transform;
    params.Indices      = res->IndexBuffer.Address + (VkDeviceSize)mesh->FirstIndex * sizeof(uint32);
    params.Vertices     = res->VertexBuffer.Address + (VkDeviceSize)mesh->FirstVertex * sizeof(vertex);
    params.Surface      = surface;
    if (command->PosedVertices)
    {
        params.Vertices = BufferWrite(drawBuffer, command->PosedVertices, mesh->VertexCount * sizeof(vertex), 16).Gpu;
    }

    params.Material.Color        = command->Params.Color;
    params.Material.Emission     = command->Params.Emission;
    params.Material.TextureCount = command->Params.TextureCount;
    if (params.Material.TextureCount)
    {
        for (uint32 TextureIndex = 0; TextureIndex < params.Material.TextureCount; ++TextureIndex)
        {
            uint32 Handle = command->Params.TextureHandles[TextureIndex];
            Assert(Handle == TEXTURE_NONE || (Handle < MAX_TEXTURES && res->Textures[Handle].View));
        }
        params.Material.TextureHandles = BufferWrite(drawBuffer, command->Params.TextureHandles,
            (VkDeviceSize)params.Material.TextureCount * sizeof(uint32), alignof(uint32)).Gpu;
    }

    return BufferWrite(drawBuffer, &params, sizeof(params), 16).Gpu;
}

internal void SetViewport(VkCommandBuffer cmd, VkExtent2D size)
{
    VkViewport viewport{};
    viewport.width    = (float)size.width;
    viewport.height   = (float)size.height;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewportWithCount(cmd, 1, &viewport);

    VkRect2D scissor{};
    scissor.extent = size;
    vkCmdSetScissorWithCount(cmd, 1, &scissor);
}

internal void BindPipelineState(vulkan_context *context, VkCommandBuffer cmd, render_pipeline *pipeline)
{
    VkShaderStageFlagBits stages[2] = { VK_SHADER_STAGE_VERTEX_BIT, VK_SHADER_STAGE_FRAGMENT_BIT };
    VkShaderEXT shaders[2] = { pipeline->Vert, pipeline->Frag };

    context->CmdBindShadersEXT(cmd, 2, stages, shaders);

    ApplyFixedState(context, cmd);
    ApplyRenderState(context, cmd, &pipeline->DefaultState);
}

internal void DrawFullscreen(vulkan_context *context, VkCommandBuffer cmd, vulkan_resources *res, gpu_buffer *drawBuffer, render_pipeline *pipeline, uint32 textureSlot)
{
    if (pipeline->Vert == VK_NULL_HANDLE)
    {
        return;
    }

    BindPipelineState(context, cmd, pipeline);

    image_params params = {};
    params.TextureSlot = textureSlot;

    PushDrawParams(cmd, res, drawBuffer, params);

    vkCmdDraw(cmd, 3, 1, 0, 0);
}

internal void WaitForFrame(vulkan_context *context)
{
    if (context->frameIndex < MAX_FRAMES_IN_FLIGHT)
    {
        return;
    }

    uint64 waitValue = context->frameIndex - MAX_FRAMES_IN_FLIGHT + 1;

    VkSemaphoreWaitInfo waitInfo{};
    waitInfo.sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    waitInfo.semaphoreCount = 1;
    waitInfo.pSemaphores    = &context->frameTimeline;
    waitInfo.pValues        = &waitValue;

    vkWaitSemaphores(context->device, &waitInfo, UINT64_MAX);
}

internal vulkan_frame BeginFrame(vulkan_context *context, vulkan_resources *res)
{
    vulkan_frame Frame = {};

    Frame.Slot = (uint32)(context->frameIndex % MAX_FRAMES_IN_FLIGHT);

    VkResult acquire = vkAcquireNextImageKHR(context->device, context->swapchain, UINT64_MAX, context->imageAvailableSemaphores[Frame.Slot], VK_NULL_HANDLE, &Frame.ImageIndex);
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR)
    {
        Frame.NeedsResize = true;
        return Frame;
    }

    if (acquire == VK_SUBOPTIMAL_KHR)
    {
        Frame.NeedsResize = true;
    }

    ResetBuffer(&res->DrawBuffers[Frame.Slot]);

    Frame.Globals = BufferSlot(&res->GlobalsBuffer, Frame.Slot, sizeof(frame_globals));
    *(frame_globals *)Frame.Globals.Cpu = {};

    VkCommandBuffer cmd = context->commandBuffers[Frame.Slot];
    vkResetCommandBuffer(cmd, 0);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0;
    beginInfo.pInheritanceInfo = nullptr;
    vkBeginCommandBuffer(cmd, &beginInfo);

    SetViewport(cmd, context->swapchainExtent);
    BindGlobals(cmd, res->PipelineLayout, Frame.Globals.Gpu);

    Frame.Cmd   = cmd;
    Frame.Ready = true;
    return Frame;
}

internal void EndFrame(vulkan_context *context, vulkan_frame *Frame)
{
    vkEndCommandBuffer(Frame->Cmd);

    VkSemaphoreSubmitInfo waitSem{};
    waitSem.sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    waitSem.semaphore = context->imageAvailableSemaphores[Frame->Slot];
    waitSem.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSemaphoreSubmitInfo signalSems[2] = {};
    signalSems[0].sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signalSems[0].semaphore = context->renderFinishedSemaphores[Frame->ImageIndex];
    signalSems[0].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

    signalSems[1].sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signalSems[1].semaphore = context->frameTimeline;
    signalSems[1].value     = context->frameIndex + 1;
    signalSems[1].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

    VkCommandBufferSubmitInfo cmdInfo{};
    cmdInfo.sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    cmdInfo.commandBuffer = Frame->Cmd;

    VkSubmitInfo2 submitInfo{};
    submitInfo.sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submitInfo.waitSemaphoreInfoCount   = 1;
    submitInfo.pWaitSemaphoreInfos      = &waitSem;
    submitInfo.commandBufferInfoCount   = 1;
    submitInfo.pCommandBufferInfos      = &cmdInfo;
    submitInfo.signalSemaphoreInfoCount = 2;
    submitInfo.pSignalSemaphoreInfos    = signalSems;

    VkResult submitResult = vkQueueSubmit2(context->graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
    if (submitResult != VK_SUCCESS)
    {
        DebugLog("Fail to submit draw command buffer: VkResult=%d, frame=%llu\n", (int)submitResult, (unsigned long long)context->frameIndex);
#if ENGINE_INTERNAL
        fflush(stdout);
#endif
        return;
    }

    context->frameIndex++;

    VkSemaphore    signalSemaphores[] = { context->renderFinishedSemaphores[Frame->ImageIndex] };
    VkSwapchainKHR swapchains[]       = { context->swapchain };
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &Frame->ImageIndex;

    VkResult present = vkQueuePresentKHR(context->presentQueue, &presentInfo);
    if (present == VK_ERROR_OUT_OF_DATE_KHR || present == VK_SUBOPTIMAL_KHR)
    {
        Frame->NeedsResize = true;
    }
}
