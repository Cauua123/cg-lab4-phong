#pragma once
#include "Window.h"
#include <fstream>
#include <cstring>
#include <string>
#include <algorithm>

inline void check(VkResult r) {
    if (r != VK_SUCCESS) throw std::runtime_error("Vulkan error " + std::to_string(r));
}

struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
};

class Renderer {
    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice gpu{};
    VkDevice device{};
    uint32_t family = 0;
    VkQueue queue{};
    VkSwapchainKHR swap{};
    VkFormat format{};
    VkExtent2D extent{};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    Buffer vertices, uniform;
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool pool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkCommandPool commands{};
    VkCommandBuffer cmd{};
    VkSemaphore available{};
    std::vector<VkSemaphore> finished;

    void createDevice(SDL_Window* window);
    void createSwapChain();
    Buffer buffer(VkDeviceSize size, VkBufferUsageFlags usage);
    void upload(Buffer dest, const void* src, size_t size);
    void createBuffers();
    VkShaderModule shader(const char* name);
    void createPipeline();
    void record(uint32_t i, bool clearOnly);
public:
    Renderer(SDL_Window* window);
    void draw(const Scene& scene);
    ~Renderer();
};
