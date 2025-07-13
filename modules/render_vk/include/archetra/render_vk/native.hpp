#pragma once

#include <vulkan/vulkan.h>

namespace archetra::render_vk {

// Both handles belong to the host and must outlive the renderer.
struct Surface {
    VkInstance instance;
    VkSurfaceKHR surface;
};

} // namespace archetra::render_vk
