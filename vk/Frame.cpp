#include "Renderer.h"

Renderer::Renderer(SDL_Window* window) {
    createDevice(window);
    createSwapChain();
    createBuffers();
    createPipeline();
    VkCommandPoolCreateInfo p{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    p.queueFamilyIndex = family;
    check(vkCreateCommandPool(device,&p,nullptr,&commands));
    VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    a.commandPool = commands;
    a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    a.commandBufferCount = 1;
    check(vkAllocateCommandBuffers(device,&a,&cmd));
    VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    check(vkCreateSemaphore(device,&s,nullptr,&available));
    finished.resize(images.size());
    for (auto& semaphore : finished)
        check(vkCreateSemaphore(device,&s,nullptr,&semaphore));
}

void Renderer::record(uint32_t i, bool clearOnly) {
    check(vkResetCommandPool(device,commands,0));
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    check(vkBeginCommandBuffer(cmd,&begin));

    // Предыдущий кадр не нужен, всё изображение будет очищено.
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.image = images[i];
    b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    b.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    auto output = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    vkCmdPipelineBarrier(cmd,output,output,0,0,nullptr,0,nullptr,1,&b);

    VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    color.imageView = views[i];
    color.imageLayout = b.newLayout;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.clearValue.color = {{0.055f,0.09f,0.16f,1}};
    VkRenderingInfo render{VK_STRUCTURE_TYPE_RENDERING_INFO};
    render.renderArea.extent = extent;
    render.layerCount = render.colorAttachmentCount = 1;
    render.pColorAttachments = &color;
    vkCmdBeginRendering(cmd,&render);
    VkDeviceSize offset = 0;
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&offset);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);
    if (!clearOnly) vkCmdDraw(cmd,36,1,0,0);
    vkCmdEndRendering(cmd);

    b.oldLayout = b.newLayout;
    b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    b.dstAccessMask = 0;
    vkCmdPipelineBarrier(cmd,output,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&b);
    check(vkEndCommandBuffer(cmd));
}

void Renderer::draw(const Scene& scene) {
    uint32_t i;
    VkResult r = vkAcquireNextImageKHR(device,swap,UINT64_MAX,available,VK_NULL_HANDLE,&i);
    if (r != VK_SUBOPTIMAL_KHR) check(r);
    Constants data = scene.data;
    data.aspect = float(extent.width)/extent.height;
    upload(uniform,&data,sizeof(data));
    record(i,scene.clearOnly);

    VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &available;
    submit.pWaitDstStageMask = &stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &finished[i];
    check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &finished[i];
    present.swapchainCount = 1;
    present.pSwapchains = &swap;
    present.pImageIndices = &i;
    r = vkQueuePresentKHR(queue,&present);
    if (r != VK_SUBOPTIMAL_KHR) check(r);
    // В работе один кадр за раз, можно переиспользовать uniform и cmd.
    check(vkQueueWaitIdle(queue));
}

Renderer::~Renderer() {
    vkDeviceWaitIdle(device);
    for (auto s : finished) vkDestroySemaphore(device,s,nullptr);
    vkDestroySemaphore(device,available,nullptr);
    vkDestroyCommandPool(device,commands,nullptr);
    vkDestroyPipeline(device,pipeline,nullptr);
    vkDestroyPipelineLayout(device,layout,nullptr);
    vkDestroyDescriptorPool(device,pool,nullptr);
    vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
    for (auto b : {vertices,uniform}) {
        vkDestroyBuffer(device,b.handle,nullptr);
        vkFreeMemory(device,b.memory,nullptr);
    }
    for (auto view : views) vkDestroyImageView(device,view,nullptr);
    vkDestroySwapchainKHR(device,swap,nullptr);
    vkDestroyDevice(device,nullptr);
    vkDestroySurfaceKHR(instance,surface,nullptr);
    vkDestroyInstance(instance,nullptr);
}
