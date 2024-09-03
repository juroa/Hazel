# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp) [![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md)<br>
[![3D Math](https://img.shields.io/badge/Math-Column--Major_3D-3B5998)](modules/math/include/archetra/math/math.hpp) [![Archetype ECS](https://img.shields.io/badge/ECS-Archetype_Storage-2E7D32)](modules/ecs/include/archetra/ecs/world.hpp) [![Spatial Solver](https://img.shields.io/badge/Spatial-Keep_World_Solver-00796B)](modules/spatial/include/archetra/spatial/spatial.hpp)

Small C++20 libraries for transform hierarchies, archetype ECS, 3D math, GLFW windowing, and OpenGL 3.3 rendering. Modules stay decoupled so you only link what you use.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.3.8 is fetched automatically (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/interactive_assembly/interactive_assembly
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or turn off `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for CPU-only builds.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::ECS Archetra::Spatial)
```

```cpp
#include <archetra/ecs/world.hpp>
#include <archetra/spatial/spatial.hpp>
#include <cstdio>
#include <vector>

struct Transform {
    archetra::math::Mat4 local;
    archetra::spatial::NodeIndex parent;
};

int main()
{
    namespace math = archetra::math;
    namespace spatial = archetra::spatial;

    archetra::ecs::World world;
    const auto rail = world.create();
    const auto block = world.create();
    world.emplace<Transform>(rail, math::translation({10.f, 0.f, 0.f}), spatial::no_parent);
    world.emplace<Transform>(block, math::translation({2.f, 0.f, 0.f}), spatial::NodeIndex{0});

    std::vector<spatial::Node> nodes{
        {world.try_get<Transform>(rail)->parent, world.try_get<Transform>(rail)->local},
        {world.try_get<Transform>(block)->parent, world.try_get<Transform>(block)->local},
    };
    const auto moved = spatial::reparented_node(
        nodes, 1, spatial::no_parent, spatial::ReparentMode::keep_world);
    *world.try_get<Transform>(block) = {moved.local, moved.parent};
    nodes[1] = moved;

    const auto worlds = spatial::compute_world_transforms(nodes);
    std::printf("block local x=%.1f, world x=%.1f\n",
                world.try_get<Transform>(block)->local(0, 3), worlds[1](0, 3));
}
```

Output: `block local x=12.0, world x=12.0`. See [examples/ecs_hierarchy/hierarchy.cpp](examples/ecs_hierarchy/hierarchy.cpp) for `std::optional<Entity>` parent mapping and [examples/interactive_assembly/assembly.cpp](examples/interactive_assembly/assembly.cpp) for the interactive 3D arm demo.

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::Spatial` | `ARCHETRA_BUILD_SPATIAL` | [spatial.hpp](modules/spatial/include/archetra/spatial/spatial.hpp) | Forest validation, world transforms, `keep_local` and `keep_world` reparent |
| `Archetra::ECS` | `ARCHETRA_BUILD_ECS` | [world.hpp](modules/ecs/include/archetra/ecs/world.hpp), [entity.hpp](modules/ecs/include/archetra/ecs/entity.hpp) | Single-threaded archetype `World`, generational `Entity`, typed `each` |
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | GLFW session, GL 3.3 window, held and latched key input |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | 2D and 3D `Mesh`, `Program::set_mat4`, optional `DepthTest::less` |

Design notes live in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), external CMake setup in [tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt), and tests under [tests/](tests/).
