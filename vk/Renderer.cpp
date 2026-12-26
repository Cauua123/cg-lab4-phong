#include "Renderer.h"

void Renderer::createDevice(SDL_Window* window) {
    unsigned count = 0;
    if (!SDL_Vulkan_GetInstanceExtensions(window,&count,nullptr))
        throw std::runtime_error(SDL_GetError());
    std::vector<const char*> names(count);
    if (!SDL_Vulkan_GetInstanceExtensions(window,&count,names.data()))
        throw std::runtime_error(SDL_GetError());
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;
    info.enabledExtensionCount = count;
    info.ppEnabledExtensionNames = names.data();
    check(vkCreateInstance(&info,nullptr,&instance));
    if (!SDL_Vulkan_CreateSurface(window,instance,&surface))
        throw std::runtime_error(SDL_GetError());

    // Ищем одну очередь для рисования и вывода изображения в окно.
    check(vkEnumeratePhysicalDevices(instance,&count,nullptr));
    std::vector<VkPhysicalDevice> devices(count);
    check(vkEnumeratePhysicalDevices(instance,&count,devices.data()));
    for (auto candidate : devices) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(candidate,&props);
        if (props.apiVersion < VK_API_VERSION_1_3) continue;
        VkPhysicalDeviceDynamicRenderingFeatures dynamic{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        features.pNext = &dynamic;
        vkGetPhysicalDeviceFeatures2(candidate,&features);
        if (!dynamic.dynamicRendering) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate,&count,nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate,&count,families.data());
        for (unsigned i = 0; i < count; ++i) {
            VkBool32 present;
            check(vkGetPhysicalDeviceSurfaceSupportKHR(candidate,i,surface,&present));
            if (present && (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                family = i;
                gpu = candidate;
                break;
            }
        }
        if (gpu) break;
    }
    if (!gpu) throw std::runtime_error("Vulkan 1.3 with dynamic rendering required");
    float priority = 1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex = family;
    q.queueCount = 1;
    q.pQueuePriorities = &priority;
    VkPhysicalDeviceDynamicRenderingFeatures dynamic{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
    dynamic.dynamicRendering = VK_TRUE;
    const char* extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    d.pNext = &dynamic;
    d.queueCreateInfoCount = 1;
    d.pQueueCreateInfos = &q;
    d.enabledExtensionCount = 1;
    d.ppEnabledExtensionNames = &extension;
    check(vkCreateDevice(gpu,&d,nullptr,&device));
    vkGetDeviceQueue(device,family,0,&queue);
}

void Renderer::createSwapChain() {
    VkSurfaceCapabilitiesKHR caps;
    check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps));
    uint32_t count;
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,nullptr));
    if (!count) throw std::runtime_error("No surface formats");
    std::vector<VkSurfaceFormatKHR> formats(count);
    check(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,formats.data()));
    auto selected = formats[0];
    for (auto f : formats)
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM) selected = f;
    format = selected.format;
    extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = std::clamp(uint32_t(Width),caps.minImageExtent.width,caps.maxImageExtent.width);
        extent.height = std::clamp(uint32_t(Height),caps.minImageExtent.height,caps.maxImageExtent.height);
    }
    VkSwapchainCreateInfoKHR s{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    s.surface = surface;
    s.minImageCount = caps.minImageCount + 1;
    if (caps.maxImageCount) s.minImageCount = std::min(s.minImageCount,caps.maxImageCount);
    s.imageFormat = format;
    s.imageColorSpace = selected.colorSpace;
    s.imageExtent = extent;
    s.imageArrayLayers = 1;
    s.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    s.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    s.preTransform = caps.currentTransform;
    s.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    s.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    s.clipped = VK_TRUE;
    check(vkCreateSwapchainKHR(device,&s,nullptr,&swap));
    check(vkGetSwapchainImagesKHR(device,swap,&count,nullptr));
    images.resize(count);
    views.resize(count);
    check(vkGetSwapchainImagesKHR(device,swap,&count,images.data()));
    for (unsigned i = 0; i < count; i++) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = images[i];
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.format = format;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        check(vkCreateImageView(device,&v,nullptr,&views[i]));
    }
}

Buffer Renderer::buffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    Buffer b;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage;
    check(vkCreateBuffer(device,&info,nullptr,&b.handle));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device,b.handle,&req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu,&props);
    // Память доступна процессору, изменения видны GPU без ручного flush.
    VkMemoryPropertyFlags flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                  VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (unsigned i = 0; i < props.memoryTypeCount; ++i) {
        if (!(req.memoryTypeBits & (1u << i))) continue;
        if ((props.memoryTypes[i].propertyFlags & flags) != flags) continue;
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        a.allocationSize = req.size;
        a.memoryTypeIndex = i;
        check(vkAllocateMemory(device,&a,nullptr,&b.memory));
        check(vkBindBufferMemory(device,b.handle,b.memory,0));
        return b;
    }
    throw std::runtime_error("No suitable memory type");
}

void Renderer::upload(Buffer dest, const void* src, size_t size) {
    void* ptr;
    check(vkMapMemory(device,dest.memory,0,size,0,&ptr));
    std::memcpy(ptr,src,size);
    vkUnmapMemory(device,dest.memory);
}

void Renderer::createBuffers() {
    auto cube = makeCube();
    size_t bytes = cube.size()*sizeof(Vertex);
    vertices = buffer(bytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    upload(vertices,cube.data(),bytes);
    uniform = buffer(sizeof(Constants),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);

    // Связываем uniform с binding 0 вершинного шейдера.
    VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,
                                         VK_SHADER_STAGE_VERTEX_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo l{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    l.bindingCount = 1;
    l.pBindings = &binding;
    check(vkCreateDescriptorSetLayout(device,&l,nullptr,&setLayout));
    VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1};
    VkDescriptorPoolCreateInfo p{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    p.maxSets = p.poolSizeCount = 1;
    p.pPoolSizes = &size;
    check(vkCreateDescriptorPool(device,&p,nullptr,&pool));
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool = pool;
    alloc.descriptorSetCount = 1;
    alloc.pSetLayouts = &setLayout;
    check(vkAllocateDescriptorSets(device,&alloc,&set));
    VkDescriptorBufferInfo data{uniform.handle,0,sizeof(Constants)};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &data;
    vkUpdateDescriptorSets(device,1,&write,0,nullptr);
}
