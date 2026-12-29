#include "Vulkan.h"

enum depth_mode
{
    Depth_None = 0,
    Depth_Clear,
    Depth_Load,
};

struct frame_targets
{
    gpu_image Depth;
    gpu_image Scene;
    gpu_image Post;
};

internal gpu_image CreateDepthTarget(vulkan_context *context, VkExtent2D size, VkCommandBuffer cmd)
{
    VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;

    gpu_image target = CreateImage(context, Image_DepthTarget, depthFormat, size.width, size.height, 1, 1);

    CmdImageToGeneral(cmd, target.Image, VK_IMAGE_ASPECT_DEPTH_BIT, 1, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0);

    return target;
}

internal gpu_image CreateRenderTarget(vulkan_context *context, descriptor_heap *heap, uint32 textureSlot, VkFormat format, VkExtent2D size, VkCommandBuffer cmd)
{
    gpu_image target = CreateImage(context, Image_ColorTarget, format, size.width, size.height, 1, 1);

    CmdImageToGeneral(cmd, target.Image, VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0);

    WriteHeapImage(context, heap, BINDING_TEXTURES, textureSlot, target.View);

    return target;
}

internal frame_targets CreateFrameTargets(vulkan_context *context, descriptor_heap *heap, VkCommandBuffer cmd)
{
    frame_targets targets = {};
    targets.Depth = CreateDepthTarget(context, context->swapchainExtent, cmd);
    targets.Scene = CreateRenderTarget(context, heap, TEXTURE_SLOT_SCENE, VK_FORMAT_R16G16B16A16_SFLOAT, context->swapchainExtent, cmd);
    targets.Post  = CreateRenderTarget(context, heap, TEXTURE_SLOT_POST,  VK_FORMAT_R16G16B16A16_SFLOAT, context->swapchainExtent, cmd);

    return targets;
}

internal void DestroyFrameTargets(vulkan_context *context, frame_targets *targets)
{
    DestroyImage(context, &targets->Depth);
    DestroyImage(context, &targets->Scene);
    DestroyImage(context, &targets->Post);
}

internal VkRenderingAttachmentInfo PassAttachment(VkImageView view, VkAttachmentLoadOp loadOp)
{
    VkRenderingAttachmentInfo attachment{};
    attachment.sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    attachment.imageView   = view;
    attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    attachment.loadOp      = loadOp;
    attachment.storeOp     = VK_ATTACHMENT_STORE_OP_STORE;

    return attachment;
}

internal void BeginRendering(VkExtent2D size, uint32 colorCount, const VkRenderingAttachmentInfo *colors, const VkRenderingAttachmentInfo *depth, VkCommandBuffer cmd)
{
    VkViewport viewport{};
    viewport.width    = (float)size.width;
    viewport.height   = (float)size.height;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewportWithCount(cmd, 1, &viewport);

    VkRect2D scissor{};
    scissor.extent = size;
    vkCmdSetScissorWithCount(cmd, 1, &scissor);

    VkRenderingInfo rendering{};
    rendering.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea           = scissor;
    rendering.layerCount           = 1;
    rendering.colorAttachmentCount = colorCount;
    rendering.pColorAttachments    = colors;
    rendering.pDepthAttachment     = depth;
    vkCmdBeginRendering(cmd, &rendering);
}

internal void BeginPass(vulkan_context *context, VkCommandBuffer cmd, VkImageView colorTarget, VkImageView depthTarget, VkAttachmentLoadOp colorLoad, Vector4 clearColor, depth_mode depthMode)
{
    VkRenderingAttachmentInfo color = PassAttachment(colorTarget, colorLoad);

    color.clearValue.color.float32[0] = clearColor.X;
    color.clearValue.color.float32[1] = clearColor.Y;
    color.clearValue.color.float32[2] = clearColor.Z;
    color.clearValue.color.float32[3] = clearColor.W;

    VkRenderingAttachmentInfo depth = PassAttachment(depthTarget, (depthMode == Depth_Clear) ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD);
    depth.clearValue.depthStencil.depth = 1.0f;

    BeginRendering(context->swapchainExtent, 1, &color, (depthMode != Depth_None) ? &depth : nullptr, cmd);
}

internal void EndPass(VkCommandBuffer cmd)
{
    vkCmdEndRendering(cmd);
}

internal void GpuBarrier(VkCommandBuffer cmd, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess, VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess)
{
    VkMemoryBarrier2 barrier{};
    barrier.sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask  = srcStage;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask  = dstStage;
    barrier.dstAccessMask = dstAccess;

    VkDependencyInfo dependency{};
    dependency.sType              = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers    = &barrier;

    vkCmdPipelineBarrier2(cmd, &dependency);
}
