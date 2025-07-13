#include <archetra/platform_glfw/window.hpp>
#include <archetra/platform_glfw/native.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

namespace archetra::platform {
namespace {

bool session_active = false; // Main thread only.

// Same order as Key. Keep native codes out of the public interface.
constexpr std::array key_codes{
    GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D,
    GLFW_KEY_UP, GLFW_KEY_LEFT, GLFW_KEY_DOWN, GLFW_KEY_RIGHT, GLFW_KEY_R
};
static_assert(key_codes.size() == static_cast<std::size_t>(Key::count));

// GLFW retains the last error until read. Clear it before attributing a
// failure to a particular call, even if a native caller left it pending.
void check_error(const char* operation)
{
    const char* description = nullptr;
    const int code = glfwGetError(&description);
    if (code != GLFW_NO_ERROR) {
        throw std::runtime_error(std::string(operation) + " (GLFW " + std::to_string(code)
                                 + "): " + (description ? description : "unknown error"));
    }
}

void report_diagnostic() noexcept
{
    const char* description = nullptr;
    const int code = glfwGetError(&description);
    if (code != GLFW_NO_ERROR)
        std::fprintf(stderr, "GLFW %d: %s\n", code, description ? description : "unknown error");
}

} // namespace

Session::Session()
{
    if (session_active)
        throw std::logic_error("A GLFW Session is already active");

    glfwGetError(nullptr);
    if (!glfwInit()) {
        check_error("glfwInit");
        throw std::runtime_error("glfwInit failed");
    }
    session_active = true;
    report_diagnostic();
}

Session::~Session()
{
    glfwTerminate();
    session_active = false;
}

void Session::poll_events() const
{
    glfwGetError(nullptr);
    glfwPollEvents();
    report_diagnostic();
}

void Session::wait_events() const
{
    glfwGetError(nullptr);
    glfwWaitEvents();
    report_diagnostic();
}

Window::Window(Session&, int width, int height, const char* title, ClientApi api) : api_(api)
{
    if (!title || width <= 0 || height <= 0)
        throw std::invalid_argument("Window needs a title and positive dimensions");

    glfwGetError(nullptr);
    glfwDefaultWindowHints();
    if (api == ClientApi::none) {
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    } else if (api == ClientApi::opengl) {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    } else {
        throw std::invalid_argument("Unknown window client API");
    }
    check_error("GLFW window hints");

    handle_ = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!handle_) {
        check_error("glfwCreateWindow");
        throw std::runtime_error("glfwCreateWindow returned null");
    }
    glfwSetWindowUserPointer(handle_, this);
    glfwSetKeyCallback(handle_, [](GLFWwindow* handle, int key, int, int action, int) noexcept {
        if (action != GLFW_PRESS)
            return;
        auto* window = static_cast<Window*>(glfwGetWindowUserPointer(handle));
        for (std::size_t i = 0; i < key_codes.size(); ++i) {
            if (key_codes[i] == key) {
                window->pressed_[i] = true;
                break;
            }
        }
    });
    report_diagnostic();
}

Window::~Window()
{
    glfwDestroyWindow(handle_);
}

GLFWwindow* native_handle(Window& window) noexcept
{
    return window.handle_;
}

void Window::make_current()
{
    if (api_ != ClientApi::opengl)
        throw std::logic_error("Window has no OpenGL context");
    glfwGetError(nullptr);
    glfwMakeContextCurrent(handle_);
    if (glfwGetCurrentContext() != handle_) {
        check_error("glfwMakeContextCurrent");
        throw std::runtime_error("GLFW did not make the requested context current");
    }
    report_diagnostic();
    glfwSwapInterval(1);
    report_diagnostic();
}

bool Window::should_close() const
{
    return glfwWindowShouldClose(handle_) == GLFW_TRUE;
}

FramebufferSize Window::framebuffer_size() const
{
    FramebufferSize size{};
    glfwGetError(nullptr);
    glfwGetFramebufferSize(handle_, &size.width, &size.height);
    check_error("glfwGetFramebufferSize");
    return size;
}

void Window::swap_buffers()
{
    if (api_ != ClientApi::opengl)
        throw std::logic_error("Window has no OpenGL buffers");
    glfwGetError(nullptr);
    glfwSwapBuffers(handle_);
    check_error("glfwSwapBuffers");
}

void Window::set_title(const char* title)
{
    if (!title)
        throw std::invalid_argument("Window title cannot be null");
    glfwGetError(nullptr);
    glfwSetWindowTitle(handle_, title);
    check_error("glfwSetWindowTitle");
}

bool Window::key_down(Key key) const
{
    return glfwGetKey(handle_, key_codes.at(static_cast<std::size_t>(key))) == GLFW_PRESS;
}

bool Window::take_key_press(Key key)
{
    return std::exchange(pressed_.at(static_cast<std::size_t>(key)), false);
}

GlProc get_gl_proc_address(const char* name) noexcept
{
    if (!name)
        return nullptr;
    const auto proc = glfwGetProcAddress(name);
    if (!proc)
        glfwGetError(nullptr); // The null result already conveys failure.
    return proc;
}

} // namespace archetra::platform
