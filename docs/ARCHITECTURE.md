# Architecture

Archetra is split into small C++20 static libraries instead of one big engine runtime. Your executable owns `main`, the window, and the frame loop, and only links what it uses. Any module can be turned off with its `ARCHETRA_BUILD_<NAME>` CMake option.

| Target | Option | Dependencies |
|---|---|---|
| [Archetra::PlatformGLFW](../modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | `ARCHETRA_BUILD_PLATFORM_GLFW` | GLFW 3.3.8 |
| [Archetra::RenderGL](../modules/render_gl/include/archetra/render_gl/render.hpp) | `ARCHETRA_BUILD_RENDER_GL` | Bundled glad (OpenGL 3.3 core) |

## Windowing and OpenGL

`RenderGL` does not depend on GLFW, so it can sit inside any context host. Create `platform::Session` and `platform::Window` on the main thread, call `window.make_current()`, and pass `platform::get_gl_proc_address` to `render_gl::initialize`.

`Program` and `Mesh` are move-only wrappers around GL handles; shader strings and vertex spans are only read during the constructor call. Pass `window.framebuffer_size()` (in pixels) to `begin_frame` (see [hello_triangle](../examples/hello_triangle/main.cpp)). When minimized (`0x0`), `begin_frame` returns `false` without calling GL so the loop can sleep in `wait_events()`. Destroy GPU objects before tearing down `Window` and `Session`.
