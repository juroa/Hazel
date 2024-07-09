# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp) [![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md)<br>
[![3D Math](https://img.shields.io/badge/Math-Column--Major_3D-3B5998)](modules/math/include/archetra/math/math.hpp) [![Archetype ECS](https://img.shields.io/badge/ECS-Archetype_Storage-2E7D32)](modules/ecs/include/archetra/ecs/world.hpp) [![Spatial Solver](https://img.shields.io/badge/Spatial-Keep_World_Solver-00796B)](modules/spatial/include/archetra/spatial/spatial.hpp)

Small C++20 libraries for transform hierarchies, archetype ECS, 3D math, GLFW windowing, and OpenGL 3.3 rendering.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.3.8 is fetched automatically (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/spatial_arm/spatial_arm
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or turn off `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for CPU-only builds.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::Spatial)
```

```cpp
#include <archetra/spatial/spatial.hpp>
#include <cstdio>
#include <vector>

int main()
{
    namespace math = archetra::math;
    namespace spatial = archetra::spatial;

    std::vector<spatial::Node> nodes{
        {spatial::no_parent, math::translation({10.f, 0.f, 0.f})},
        {0, math::translation({2.f, 0.f, 0.f})},
    };
    const auto before = spatial::compute_world_transforms(nodes);

    nodes[1] = spatial::reparented_node(
        nodes, 1, spatial::no_parent, spatial::ReparentMode::keep_world);
    const auto after = spatial::compute_world_transforms(nodes);

    std::printf("world x: %.1f -> %.1f, new local x: %.1f\n",
                before[1](0, 3), after[1](0, 3), nodes[1].local(0, 3));
}
```

Output: `world x: 12.0 -> 12.0, new local x: 12.0`. Via `add_subdirectory`, examples and tests default to `OFF` ([tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::Spatial` | `ARCHETRA_BUILD_SPATIAL` | [spatial.hpp](modules/spatial/include/archetra/spatial/spatial.hpp) | Forest validation, world transforms, `keep_local` and `keep_world` reparent |
| `Archetra::ECS` | `ARCHETRA_BUILD_ECS` | [world.hpp](modules/ecs/include/archetra/ecs/world.hpp), [entity.hpp](modules/ecs/include/archetra/ecs/entity.hpp) | Single-threaded archetype `World`, generational `Entity`, typed `each` |
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | GLFW session, GL 3.3 window, held and latched key input |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | 2D and 3D `Mesh`, `Program::set_mat4`, optional `DepthTest::less` |

- `Spatial` expects finite affine matrices with bottom row `(0, 0, 0, 1)`. `keep_world` solves in `double` and throws `std::domain_error` if the target parent is singular or too ill-conditioned to preserve the world pose in `float`.

More details in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), demos under [examples/](examples/), and tests under [tests/](tests/).
