#pragma once

struct GLFWwindow;

namespace archetra::platform {

// Use one session and one window on the main thread. Destroy the window first.
class Session {
public:
    Session();
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void poll_events() const;
    void wait_events() const;
};

struct FramebufferSize {
    int width;
    int height;
};

class Window {
public:
    Window(Session&, int width, int height, const char* title);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // Also requests VSync (swap interval 1) on the current context.
    void make_current();
    [[nodiscard]] bool should_close() const;
    [[nodiscard]] FramebufferSize framebuffer_size() const;
    void swap_buffers();

private:
    GLFWwindow* handle_;
};

// Returns null for a null name or failed lookup. A successful address is
// valid only during the lifetime of the current context.
using GlProc = void (*)();
GlProc get_gl_proc_address(const char* name) noexcept;

} // namespace archetra::platform
