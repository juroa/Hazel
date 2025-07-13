#pragma once

#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_vk/native.hpp>

#include <atomic>

namespace demo {

void select_loader(); // Before Session.

struct Validation {
    enum Mode { off, core, sync } mode = off;
    std::atomic_bool failed{};
    Validation(int argc, char** argv);
};

class WindowSurface {
public:
    WindowSurface(archetra::platform::Window&, Validation&);
    ~WindowSurface();
    WindowSurface(const WindowSurface&) = delete;
    WindowSurface& operator=(const WindowSurface&) = delete;

    archetra::render_vk::Surface borrow() const { return handles_; }

private:
    WindowSurface() = default;
    archetra::render_vk::Surface handles_{};
    VkDebugUtilsMessengerEXT messenger_{};
    PFN_vkDestroyDebugUtilsMessengerEXT destroy_{};
};

} // namespace demo
