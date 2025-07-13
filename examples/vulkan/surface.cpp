#include "surface.hpp"

#include <archetra/platform_glfw/native.hpp>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace demo {
namespace {

void check(VkResult result, const char* operation)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " returned " + std::to_string(result));
}

VKAPI_ATTR VkBool32 VKAPI_CALL report(VkDebugUtilsMessageSeverityFlagBitsEXT,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void* user)
{
    static_cast<Validation*>(user)->failed = true;
    std::fprintf(stderr, "Vulkan validation: %s\n", data->pMessage);
    return VK_FALSE;
}

} // namespace

void select_loader()
{
    glfwInitVulkanLoader(vkGetInstanceProcAddr);
}

Validation::Validation(int argc, char** argv)
{
    if (argc == 1)
        return;
    const std::string_view arg = argv[1];
    if (argc != 2 || (arg != "--validate" && arg != "--sync"))
        throw std::invalid_argument("Expected --validate or --sync");
    mode = arg == "--sync" ? sync : core;
}

WindowSurface::WindowSurface(archetra::platform::Window& window, Validation& validation)
    : WindowSurface() // Ensure partial setup also runs the destructor.
{
    const auto version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"));
    uint32_t api = VK_API_VERSION_1_0;
    if (version)
        check(version(&api), "vkEnumerateInstanceVersion");
    if (api < VK_API_VERSION_1_3)
        throw std::runtime_error("Vulkan 1.3 loader required");

    uint32_t count = 0;
    const auto required = glfwGetRequiredInstanceExtensions(&count);
    if (!required)
        throw std::runtime_error("No GLFW Vulkan surface extensions");
    std::vector<const char*> extensions(required, required + count);
    extensions.push_back(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
    extensions.push_back(VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME);

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;
    const char* layer = "VK_LAYER_KHRONOS_validation";
    VkDebugUtilsMessengerCreateInfoEXT debug{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    VkValidationFeaturesEXT features{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT};
    const auto sync = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    if (validation.mode != Validation::off) {
        info.enabledLayerCount = 1;
        info.ppEnabledLayerNames = &layer;
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        debug.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        debug.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debug.pfnUserCallback = report;
        debug.pUserData = &validation;
        info.pNext = &debug;
        if (validation.mode == Validation::sync) {
            extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
            features.enabledValidationFeatureCount = 1;
            features.pEnabledValidationFeatures = &sync;
            features.pNext = &debug;
            info.pNext = &features;
        }
    }
    info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    VkInstance instance{};
    check(vkCreateInstance(&info, nullptr, &instance), "vkCreateInstance (check layer and extensions)");
    handles_.instance = instance;
    if (validation.mode != Validation::off) {
        const auto create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
        destroy_ = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (!create || !destroy_)
            throw std::runtime_error("Missing Vulkan debug messenger procedures");
        VkDebugUtilsMessengerEXT messenger{};
        check(create(instance, &debug, nullptr, &messenger), "vkCreateDebugUtilsMessengerEXT");
        messenger_ = messenger;
    }
    VkSurfaceKHR surface{};
    check(glfwCreateWindowSurface(instance, native_handle(window), nullptr, &surface),
          "glfwCreateWindowSurface");
    handles_.surface = surface;
}

WindowSurface::~WindowSurface()
{
    if (handles_.surface)
        vkDestroySurfaceKHR(handles_.instance, handles_.surface, nullptr);
    if (messenger_)
        destroy_(handles_.instance, messenger_, nullptr);
    if (handles_.instance)
        vkDestroyInstance(handles_.instance, nullptr);
}

} // namespace demo
