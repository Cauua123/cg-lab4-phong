#include "Renderer.h"

VkShaderModule Renderer::shader(const char* name) {
    std::ifstream file(name,std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error(name);
    size_t size = file.tellg();
    if (!size || size%4) throw std::runtime_error("Invalid SPIR-V size");
    std::vector<uint32_t> code(size/4);
    file.seekg(0);
    if (!file.read((char*)code.data(),size)) throw std::runtime_error(name);
    VkShaderModuleCreateInfo s{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    s.codeSize = size;
    s.pCode = code.data();
    VkShaderModule module;
    check(vkCreateShaderModule(device,&s,nullptr,&module));
    return module;
}

void Renderer::createPipeline() {
    VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    l.setLayoutCount = 1;
    l.pSetLayouts = &setLayout;
    check(vkCreatePipelineLayout(device,&l,nullptr,&layout));

    VkPipelineShaderStageCreateInfo stages[2]{};
    for (auto& s : stages) {
        s.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        s.pName = "main";
    }
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = shader("cube.vert.spv");
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = shader("cube.frag.spv");

    // В каждой вершине идут две тройки чисел: координаты и нормаль.
    VkVertexInputBindingDescription binding{0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[] = {
        {0,0,VK_FORMAT_R32G32B32_SFLOAT,0},
        {1,0,VK_FORMAT_R32G32B32_SFLOAT,sizeof(Point)}
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 2;
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{0,0,float(extent.width),float(extent.height),0,1};
    VkRect2D rect{{0,0},extent};
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    vp.pViewports = &viewport;
    vp.pScissors = &rect;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_BACK_BIT;
    raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState color{};
    color.colorWriteMask = 15;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &color;

    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;
    VkGraphicsPipelineCreateInfo p{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    p.pNext = &rendering;
    p.layout = layout;
    p.stageCount = 2;
    p.pStages = stages;
    p.pVertexInputState = &input;
    p.pInputAssemblyState = &assembly;
    p.pViewportState = &vp;
    p.pRasterizationState = &raster;
    p.pMultisampleState = &samples;
    p.pColorBlendState = &blend;
    check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&p,nullptr,&pipeline));
    for (auto& s : stages) vkDestroyShaderModule(device,s.module,nullptr);
}
