#pragma once

#include <archetra/platform_glfw/window.hpp>

namespace archetra::platform {

// Borrow only. Window retains destruction, the user pointer and callbacks.
GLFWwindow* native_handle(Window&) noexcept;

} // namespace archetra::platform
