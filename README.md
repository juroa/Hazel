# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp) [![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md) [![3D Math](https://img.shields.io/badge/Math-Column--Major_3D-3B5998)](modules/math/include/archetra/math/math.hpp)

Small C++20 static libraries for 3D math, GLFW windowing and input, and OpenGL 3.3 core rendering.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.3.8 is fetched automatically (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/rotating_cubes/rotating_cubes
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or disable `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for a CPU-only build.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::Math)
```

```cpp
#include <archetra/math/math.hpp>
#include <cstdio>
#include <numbers>

int main()
{
    namespace math = archetra::math;
    const auto view = math::look_at({0.f, 0.f, 5.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    const auto proj = math::perspective(std::numbers::pi_v<float> / 3.f, 16.f / 9.f, 0.5f, 50.f);
    if (!view || !proj)
        return 1;

    const math::Mat4 clip_from_local = *proj * *view * math::translation({0.f, 0.f, 4.5f});
    const math::Vec4 clip = clip_from_local * math::Vec4{0.f, 0.f, 0.f, 1.f};
    std::printf("ndc = (%.2f, %.2f, %.2f)\n", clip.x / clip.w, clip.y / clip.w, clip.z / clip.w);
}
```

Output: `ndc = (0.00, 0.00, -1.00)`. Examples and tests stay off by default via `add_subdirectory` (see [tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | GLFW session, GL 3.3 window, `key_down` and latched `take_key_press` |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | 2D and 3D `Mesh`, `Program::set_mat4`, optional `DepthTest::less` |

More on coordinate conventions and fixed-step input in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Demos live in [examples/](examples/) ([rotating_cubes](examples/rotating_cubes/main.cpp), [collect_squares](examples/collect_squares/game.cpp), [hello_triangle](examples/hello_triangle/main.cpp)) and tests in [tests/](tests/).
