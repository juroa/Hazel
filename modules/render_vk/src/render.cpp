#include <archetra/render_vk/render.hpp>
#include <archetra/render_vk/native.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifndef VK_EXT_swapchain_maintenance1
#error RenderVK needs Vulkan headers with VK_EXT_swapchain_maintenance1
#endif

namespace archetra::render_vk {
namespace {

constexpr auto format = VK_FORMAT_B8G8R8A8_UNORM;
constexpr auto depth_format = VK_FORMAT_D32_SFLOAT;
constexpr auto color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
constexpr VkImageSubresourceRange color_range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
constexpr VkImageSubresourceRange depth_range{VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};

void check(VkResult result, const char* operation)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " returned " + std::to_string(result));
}

// Publish a handle to its owner only after the driver reports success.
template<class Handle, class Owner, class Info, class Create>
Handle create(Owner owner, const Info& info, Create function, const char* name)
{
    Handle handle{};
    check(function(owner, &info, nullptr, &handle), name);
    return handle;
}

template<class T, class Query>
std::vector<T> enumerate(const char* name, Query query)
{
    uint32_t count = 0;
    check(query(&count, nullptr), name);
    std::vector<T> values(count);
    if (count) {
        check(query(&count, values.data()), name);
        values.resize(count);
    }
    return values;
}

bool supports(VkPhysicalDevice gpu, VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR& caps)
{
    check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps),
          "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) ||
        !(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR))
        return false;
    const auto formats = enumerate<VkSurfaceFormatKHR>("vkGetPhysicalDeviceSurfaceFormatsKHR",
        [&](auto n, auto p) { return vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, n, p); });
    const auto modes = enumerate<VkPresentModeKHR>("vkGetPhysicalDeviceSurfacePresentModesKHR",
        [&](auto n, auto p) { return vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, n, p); });
    return std::ranges::any_of(formats, [](auto f) {
        return f.format == format && f.colorSpace == color_space;
    }) && std::ranges::find(modes, VK_PRESENT_MODE_FIFO_KHR) != modes.end();
}

constexpr const char* extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME,
                                      VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME};

std::optional<uint32_t> graphics_family(VkPhysicalDevice gpu, VkSurfaceKHR surface)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(gpu, &properties);
    if (properties.apiVersion < VK_API_VERSION_1_3)
        return {};
    VkFormatProperties depth{};
    vkGetPhysicalDeviceFormatProperties(gpu, depth_format, &depth);
    if (!(depth.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
        return {};

    const auto available = enumerate<VkExtensionProperties>("vkEnumerateDeviceExtensionProperties",
        [&](auto n, auto p) { return vkEnumerateDeviceExtensionProperties(gpu, nullptr, n, p); });
    for (auto name : extensions)
        if (std::ranges::none_of(available, [&](const auto& e) {
            return std::strcmp(e.extensionName, name) == 0;
        }))
            return {};

    VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT maintenance{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT};
    VkPhysicalDeviceVulkan13Features features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                                               &maintenance};
    VkPhysicalDeviceFeatures2 all{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &features};
    vkGetPhysicalDeviceFeatures2(gpu, &all);
    if (!maintenance.swapchainMaintenance1 || !features.dynamicRendering || !features.synchronization2)
        return {};

    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, families.data());
    for (uint32_t i = 0; i < count; ++i) {
        if (!(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
            continue;
        VkBool32 present{};
        check(vkGetPhysicalDeviceSurfaceSupportKHR(gpu, i, surface, &present),
              "vkGetPhysicalDeviceSurfaceSupportKHR");
        VkSurfaceCapabilitiesKHR caps{};
        if (present && supports(gpu, surface, caps))
            return i;
    }
    return {};
}

struct Shader {
    VkDevice device;
    VkShaderModule module;

    Shader(VkDevice d, std::span<const uint32_t> code) : device(d)
    {
        if (code.empty())
            throw std::invalid_argument("Expected nonempty SPIR-V");
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size_bytes();
        info.pCode = code.data();
        module = create<VkShaderModule>(device, info, vkCreateShaderModule, "vkCreateShaderModule");
    }
    ~Shader() { vkDestroyShaderModule(device, module, nullptr); }
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
};

VkPipeline make_pipeline(VkDevice device, VkPipelineLayout layout, Shaders code)
{
    Shader vertex(device, code.vertex), fragment(device, code.fragment);
    const VkPipelineShaderStageCreateInfo stages[] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_VERTEX_BIT, vertex.module, "main"},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_FRAGMENT_BIT, fragment.module, "main"}
    };
    const VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, x)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, r)}
    };
    const VkPipelineVertexInputStateCreateInfo input{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, nullptr, 0, 1, &binding, 2, attributes};
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo dynamic{
        VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, states};
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = depth.depthWriteEnable = VK_TRUE;
    depth.depthCompareOp = VK_COMPARE_OP_LESS;
    VkPipelineColorBlendAttachmentState attachment{};
    attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &attachment;
    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;
    rendering.depthAttachmentFormat = depth_format;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rendering};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = layout;
    VkPipeline pipeline{};
    check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline),
          "vkCreateGraphicsPipelines");
    return pipeline;
}

VkDeviceMemory allocate(VkPhysicalDevice gpu, VkDevice device, VkMemoryRequirements requirements,
                        VkMemoryPropertyFlags flags)
{
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &memory);
    for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
        if ((requirements.memoryTypeBits & (1u << i)) &&
            (memory.memoryTypes[i].propertyFlags & flags) == flags) {
            VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            info.allocationSize = requirements.size;
            info.memoryTypeIndex = i;
            return create<VkDeviceMemory>(device, info, vkAllocateMemory, "vkAllocateMemory");
        }
    }
    throw std::runtime_error("No compatible memory for Vulkan resource");
}

VkImageView image_view(VkDevice device, VkImage image, VkFormat pixel_format, VkImageSubresourceRange range)
{
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = pixel_format;
    view.subresourceRange = range;
    return create<VkImageView>(device, view, vkCreateImageView, "vkCreateImageView");
}

} // namespace

struct Mesh::Data {
    VkDevice device{};
    VkBuffer buffer{};
    VkDeviceMemory memory{};
    uint32_t count{};

    ~Data()
    {
        if (buffer)
            vkDestroyBuffer(device, buffer, nullptr);
        if (memory)
            vkFreeMemory(device, memory, nullptr);
    }
};

struct Renderer::State {
    VkSurfaceKHR surface{};
    VkPhysicalDevice gpu{};
    VkDevice device{};
    VkQueue queue{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkCommandPool pool{};
    VkCommandBuffer commands{};
    VkFence acquired{}, submitted{}, presented{};
    VkSemaphore finished{};

    VkSwapchainKHR chain{};
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    VkImage depth{};
    VkDeviceMemory depth_memory{};
    VkImageView depth_view{};
    VkExtent2D extent{};
    Extent requested{};
    bool prepared{}, rebuild{}, failed{};

    void initialize(Surface pair, Shaders shaders);
    void release_chain() noexcept;
    void replace(Extent pixels);
    void record(uint32_t index, ClearColor clear, std::span<const Draw> draws);
    bool frame(ClearColor clear, std::span<const Draw> draws);
    ~State();
};

void Renderer::State::initialize(Surface pair, Shaders shaders)
{
    if (!pair.instance || !pair.surface)
        throw std::invalid_argument("Expected a live instance and surface");
    surface = pair.surface;
    const auto devices = enumerate<VkPhysicalDevice>("vkEnumeratePhysicalDevices",
        [&](auto n, auto p) { return vkEnumeratePhysicalDevices(pair.instance, n, p); });
    uint32_t family = 0;
    for (auto candidate : devices) {
        if (auto index = graphics_family(candidate, surface)) {
            gpu = candidate;
            family = *index;
            break;
        }
    }
    if (!gpu)
        throw std::runtime_error("No compatible Vulkan 1.3 device found for this surface");

    const float priority = 1;
    VkDeviceQueueCreateInfo queues{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queues.queueFamilyIndex = family;
    queues.queueCount = 1;
    queues.pQueuePriorities = &priority;
    VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT maintenance{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT};
    maintenance.swapchainMaintenance1 = VK_TRUE;
    VkPhysicalDeviceVulkan13Features features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                                               &maintenance};
    features.dynamicRendering = features.synchronization2 = VK_TRUE;
    VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &features};
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queues;
    info.enabledExtensionCount = 2;
    info.ppEnabledExtensionNames = extensions;
    device = create<VkDevice>(gpu, info, vkCreateDevice, "vkCreateDevice");
    vkGetDeviceQueue(device, family, 0, &queue);

    const VkPushConstantRange matrix{VK_SHADER_STAGE_VERTEX_BIT, 0, 64};
    VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges = &matrix;
    layout = create<VkPipelineLayout>(device, layout_info, vkCreatePipelineLayout, "vkCreatePipelineLayout");
    pipeline = make_pipeline(device, layout, shaders);

    VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool_info.queueFamilyIndex = family;
    pool = create<VkCommandPool>(device, pool_info, vkCreateCommandPool, "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocation.commandPool = pool;
    allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocation.commandBufferCount = 1;
    check(vkAllocateCommandBuffers(device, &allocation, &commands), "vkAllocateCommandBuffers");

    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    finished = create<VkSemaphore>(device, semaphore, vkCreateSemaphore, "vkCreateSemaphore");
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    for (auto* target : {&acquired, &submitted, &presented})
        *target = create<VkFence>(device, fence, vkCreateFence, "vkCreateFence");
}

void Renderer::State::release_chain() noexcept
{
    vkDestroyImageView(device, depth_view, nullptr);
    vkDestroyImage(device, depth, nullptr);
    vkFreeMemory(device, depth_memory, nullptr);
    depth_view = VK_NULL_HANDLE;
    depth = VK_NULL_HANDLE;
    depth_memory = VK_NULL_HANDLE;
    for (auto view : views)
        vkDestroyImageView(device, view, nullptr);
    views.clear();
    images.clear();
    if (chain)
        vkDestroySwapchainKHR(device, chain, nullptr);
    chain = VK_NULL_HANDLE;
}

Renderer::State::~State()
{
    if (!device)
        return;
    // Every submitted frame has already drained before its caller can release a mesh.
    release_chain();
    vkDestroyFence(device, presented, nullptr);
    vkDestroyFence(device, submitted, nullptr);
    vkDestroyFence(device, acquired, nullptr);
    vkDestroySemaphore(device, finished, nullptr);
    vkDestroyCommandPool(device, pool, nullptr);
    vkDestroyPipeline(device, pipeline, nullptr);
    vkDestroyPipelineLayout(device, layout, nullptr);
    vkDestroyDevice(device, nullptr);
}

Renderer::Renderer(Surface surface, Shaders shaders) : state_(std::make_unique<State>())
{
    state_->initialize(surface, shaders);
}

Renderer::~Renderer() = default;

Mesh::Mesh(Renderer& renderer, std::span<const Vertex> vertices) : data_(std::make_unique<Data>())
{
    const auto& state = *renderer.state_;
    if (state.failed)
        throw std::logic_error("Renderer failed");
    if (vertices.empty() || vertices.size() % 3)
        throw std::invalid_argument("Mesh requires complete nonempty triangles");
    if (vertices.size() > UINT32_MAX || vertices.size() > SIZE_MAX / sizeof(Vertex))
        throw std::length_error("Vertex count or byte size exceeds supported range");

    auto& mesh = *data_;
    mesh.device = state.device;
    mesh.count = static_cast<uint32_t>(vertices.size());
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = vertices.size_bytes();
    info.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    mesh.buffer = create<VkBuffer>(mesh.device, info, vkCreateBuffer, "vkCreateBuffer");

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(mesh.device, mesh.buffer, &requirements);
    mesh.memory = allocate(state.gpu, mesh.device, requirements,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    check(vkBindBufferMemory(mesh.device, mesh.buffer, mesh.memory, 0), "vkBindBufferMemory");
    void* bytes{};
    check(vkMapMemory(mesh.device, mesh.memory, 0, info.size, 0, &bytes), "vkMapMemory");
    std::memcpy(bytes, vertices.data(), vertices.size_bytes());
    vkUnmapMemory(mesh.device, mesh.memory);
}

Mesh::~Mesh() = default;
Mesh::Mesh(Mesh&&) noexcept = default;
Mesh& Mesh::operator=(Mesh&&) noexcept = default;

void Renderer::State::replace(Extent pixels)
{
    release_chain();
    VkSurfaceCapabilitiesKHR caps{};
    if (!supports(gpu, surface, caps))
        throw std::runtime_error("Surface lost required BGRA8 UNORM/SRGB, opaque color or FIFO support");
    if (!caps.maxImageExtent.width || !caps.maxImageExtent.height)
        return;
    extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = std::clamp(pixels.width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(pixels.height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (!extent.width || !extent.height)
        return;

    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface;
    info.minImageCount = caps.minImageCount;
    info.imageFormat = format;
    info.imageColorSpace = color_space;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    info.preTransform = caps.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    info.clipped = VK_TRUE;
    chain = create<VkSwapchainKHR>(device, info, vkCreateSwapchainKHR, "vkCreateSwapchainKHR");
    images = enumerate<VkImage>("vkGetSwapchainImagesKHR",
        [&](auto n, auto p) { return vkGetSwapchainImagesKHR(device, chain, n, p); });
    views.reserve(images.size());
    for (auto image : images)
        views.push_back(image_view(device, image, format, color_range));

    // Serial completion lets every swapchain image share this attachment.
    VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = depth_format;
    image.extent = {extent.width, extent.height, 1};
    image.mipLevels = image.arrayLayers = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.tiling = VK_IMAGE_TILING_OPTIMAL;
    image.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    depth = create<VkImage>(device, image, vkCreateImage, "vkCreateImage (depth)");
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device, depth, &requirements);
    depth_memory = allocate(gpu, device, requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkBindImageMemory(device, depth, depth_memory, 0), "vkBindImageMemory");
    depth_view = image_view(device, depth, depth_format, depth_range);
    requested = pixels;
    rebuild = false;
}

std::optional<Extent> Renderer::prepare(Extent pixels)
{
    auto& s = *state_;
    if (s.failed)
        throw std::logic_error("Renderer failed");
    s.prepared = false;
    if (!pixels.width || !pixels.height) {
        s.rebuild = true;
        return {};
    }
    if (!s.chain || s.rebuild || pixels.width != s.requested.width || pixels.height != s.requested.height) {
        s.failed = true;
        s.replace(pixels);
        s.failed = false;
    }
    if (!s.chain)
        return {};
    s.prepared = true;
    return Extent{s.extent.width, s.extent.height};
}

void Renderer::State::record(uint32_t index, ClearColor clear, std::span<const Draw> draws)
{
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");

    const auto transition = [&](VkImage image, VkImageSubresourceRange range, VkImageLayout from, VkImageLayout to,
                                VkPipelineStageFlags2 src, VkAccessFlags2 src_access,
                                VkPipelineStageFlags2 dst, VkAccessFlags2 dst_access) {
        VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        barrier.srcStageMask = src;
        barrier.srcAccessMask = src_access;
        barrier.dstStageMask = dst;
        barrier.dstAccessMask = dst_access;
        barrier.oldLayout = from;
        barrier.newLayout = to;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image;
        barrier.subresourceRange = range;
        VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dependency.imageMemoryBarrierCount = 1;
        dependency.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2(commands, &dependency);
    };
    constexpr auto color = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    constexpr auto write = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    // The host already waited for acquisition. The clear discards previous contents.
    transition(images[index], color_range, VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, 0, 0, color, write);
    constexpr auto tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    constexpr auto depth_write = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    transition(depth, depth_range, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
               tests, depth_write, tests, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | depth_write);
    VkRenderingAttachmentInfo depth_attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    depth_attachment.imageView = depth_view;
    depth_attachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    depth_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth_attachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth_attachment.clearValue.depthStencil = {1, 0};
    VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    attachment.imageView = views[index];
    attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.clearValue.color = {{clear.r, clear.g, clear.b, clear.a}};
    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea.extent = extent;
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &attachment;
    rendering.pDepthAttachment = &depth_attachment;
    vkCmdBeginRendering(commands, &rendering);
    const VkViewport viewport{0, 0, float(extent.width), float(extent.height), 0, 1};
    vkCmdSetViewport(commands, 0, 1, &viewport);
    vkCmdSetScissor(commands, 0, 1, &rendering.renderArea);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    const VkDeviceSize offset = 0;
    for (const auto& draw : draws) {
        const auto& mesh = *draw.mesh.data_;
        vkCmdBindVertexBuffers(commands, 0, 1, &mesh.buffer, &offset);
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, 64, draw.clip_from_local.data());
        vkCmdDraw(commands, mesh.count, 1, 0, 0);
    }
    vkCmdEndRendering(commands);
    transition(images[index], color_range, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, color, write, 0, 0);
    check(vkEndCommandBuffer(commands), "vkEndCommandBuffer");
}

namespace {

void complete(VkDevice device, const VkFence* fences, uint32_t count)
{
    const auto result = vkWaitForFences(device, count, fences, VK_TRUE, UINT64_MAX);
    if (result == VK_SUCCESS)
        return;
    if (result != VK_ERROR_DEVICE_LOST) {
        for (uint32_t i = 0; i < count; ++i) {
            if (vkGetFenceStatus(device, fences[i]) != VK_SUCCESS) {
                std::fputs("RenderVK: fence state uncertain after failed wait, exiting\n", stderr);
                std::_Exit(EXIT_FAILURE);
            }
        }
    }
    check(result, "vkWaitForFences");
}

} // namespace

bool Renderer::State::frame(ClearColor clear, std::span<const Draw> draws)
{
    check(vkResetCommandPool(device, pool, 0), "vkResetCommandPool");
    check(vkResetFences(device, 1, &acquired), "vkResetFences (acquire)");
    uint32_t index{};
    constexpr uint64_t timeout_ns = 100'000'000;
    const auto acquire = vkAcquireNextImageKHR(device, chain, timeout_ns, VK_NULL_HANDLE, acquired, &index);
    if (acquire == VK_TIMEOUT || acquire == VK_NOT_READY)
        return false;
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) {
        rebuild = true;
        return false;
    }
    if (acquire != VK_SUBOPTIMAL_KHR)
        check(acquire, "vkAcquireNextImageKHR");
    complete(device, &acquired, 1);
    record(index, clear, draws);

    VkCommandBufferSubmitInfo command{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    command.commandBuffer = commands;
    VkSemaphoreSubmitInfo signal{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    signal.semaphore = finished;
    signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    const VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2, nullptr, 0, 0, nullptr,
                               1, &command, 1, &signal};
    const VkSwapchainPresentFenceInfoEXT fence{
        VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_EXT, nullptr, 1, &presented};
    const VkPresentInfoKHR present_info{
        VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, &fence, 1, &finished, 1, &chain, &index, nullptr};

    const VkFence pending[] = {submitted, presented};
    check(vkResetFences(device, 2, pending), "vkResetFences (submit and present)");
    check(vkQueueSubmit2(queue, 1, &submit, submitted), "vkQueueSubmit2");
    const auto result = vkQueuePresentKHR(queue, &present_info);
    if (result == VK_ERROR_DEVICE_LOST)
        check(result, "vkQueuePresentKHR");

    // WSI rejection still enqueues semaphore consumption. Allocation failure does not.
    const bool enqueued = result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR ||
                          result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR;
    complete(device, pending, enqueued ? 2 : 1);
    rebuild = acquire == VK_SUBOPTIMAL_KHR || result == VK_SUBOPTIMAL_KHR ||
              result == VK_ERROR_OUT_OF_DATE_KHR;
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
        return false;
    if (result != VK_SUBOPTIMAL_KHR)
        check(result, "vkQueuePresentKHR");
    return true;
}

bool Renderer::present(ClearColor clear, std::span<const Draw> draws)
{
    auto& s = *state_;
    if (!std::exchange(s.prepared, false))
        throw std::logic_error("Present requires a successful prepare");
    for (const auto& draw : draws)
        if (!draw.mesh.data_ || draw.mesh.data_->device != s.device)
            throw std::invalid_argument("Empty or foreign Vulkan mesh");

    // Leave the renderer terminal if a Vulkan operation throws. Teardown retires
    // even an acquired image that could not be recorded or submitted.
    s.failed = true;
    const bool accepted = s.frame(clear, draws);
    s.failed = false;
    return accepted;
}

} // namespace archetra::render_vk
