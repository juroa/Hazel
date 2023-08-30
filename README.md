# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp) [![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md)

Small C++20 static libraries for GLFW windowing and OpenGL 3.3 core rendering. Your app keeps `main` and the render loop.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. CMake fetches GLFW 3.3.8 on first configure (offline: `-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8`; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/hello_triangle/hello_triangle
```

Pass `-LE graphics` to `ctest` if you want to skip tests that open a window.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::PlatformGLFW Archetra::RenderGL)
```

```cpp
#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

namespace platform = archetra::platform;
namespace gl = archetra::render_gl;

constexpr gl::Vertex triangle[] = {
    {-0.6f, -0.5f, 1.0f, 0.3f, 0.2f},
    { 0.6f, -0.5f, 0.1f, 0.8f, 1.0f},
    { 0.0f,  0.6f, 1.0f, 0.9f, 0.3f},
};
constexpr auto vs = R"(#version 330 core
layout(location = 0) in vec2 pos;
layout(location = 1) in vec3 col;
out vec3 tint;
void main() { tint = col; gl_Position = vec4(pos, 0.0, 1.0); }
)";
constexpr auto fs = R"(#version 330 core
in vec3 tint;
out vec4 outColor;
void main() { outColor = vec4(tint, 1.0); }
)";

int main()
{
    platform::Session session;
    platform::Window window(session, 640, 480, "Archetra");
    window.make_current();
    gl::initialize(platform::get_gl_proc_address);

    const auto program = gl::Program::from_glsl(vs, fs);
    const auto mesh = gl::Mesh::from_vertices(triangle);
    while (!window.should_close()) {
        session.poll_events();
        const auto [w, h] = window.framebuffer_size();
        if (!gl::begin_frame(w, h, {0.05f, 0.07f, 0.12f, 1.0f})) {
            session.wait_events();
            continue;
        }
        gl::draw(program, mesh);
        window.swap_buffers();
    }
}
```

When pulled in with `add_subdirectory`, examples and tests default to `OFF` (see [tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | Main-thread GLFW session, GL 3.3 core window, proc lookup |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | GL loader init, RAII `Program` and `Mesh`, frame clear and draw |

- One `Session` on the main thread; destroy `Program` and `Mesh` while the context is still current, before `Window`.
- Pass pixel dimensions from `window.framebuffer_size()` to `begin_frame`. Minimized (`0x0`) frames return `false` without touching GL.

More details in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Demo code is in [examples/hello_triangle/](examples/hello_triangle/main.cpp) and tests are under [tests/](tests/).
