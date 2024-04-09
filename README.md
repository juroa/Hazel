# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp)<br>
[![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md) [![3D Math](https://img.shields.io/badge/Math-Column--Major_3D-3B5998)](modules/math/include/archetra/math/math.hpp) [![Archetype ECS](https://img.shields.io/badge/ECS-Archetype_Storage-2E7D32)](modules/ecs/include/archetra/ecs/world.hpp)

Small C++20 libraries for archetype ECS storage, 3D math, GLFW windowing, and OpenGL 3.3 rendering.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.3.8 is fetched on first configure (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/ecs_particles/ecs_particles
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or disable `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for headless builds.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::ECS)
```

```cpp
#include <archetra/ecs/world.hpp>
#include <cstdio>
#include <vector>

struct Position { float x, y; };
struct Velocity { float dx, dy; };

int main()
{
    archetra::ecs::World world;
    const auto a = world.create();
    world.emplace<Position>(a, 1.f, 2.f);
    world.emplace<Velocity>(a, 3.f, -1.f);

    const auto b = world.create();
    world.emplace<Position>(b, 5.f, 0.f);

    std::vector<archetra::ecs::Entity> expired;
    world.each<Position, const Velocity>([&](auto e, Position& p, const Velocity& v) {
        p.x += v.dx;
        p.y += v.dy;
        expired.push_back(e);
    });
    for (auto e : expired)
        world.destroy(e);

    std::printf("a alive=%d, b.x=%.1f\n", world.alive(a), world.try_get<Position>(b)->x);
}
```

Output: `a alive=0, b.x=5.0`. When consumed via `add_subdirectory`, examples and tests default to `OFF` ([tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::ECS` | `ARCHETRA_BUILD_ECS` | [world.hpp](modules/ecs/include/archetra/ecs/world.hpp), [entity.hpp](modules/ecs/include/archetra/ecs/entity.hpp) | Single-threaded archetype `World`, generational `Entity`, typed `each` |
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | GLFW session, GL 3.3 window, held and latched key input |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | 2D and 3D `Mesh`, `Program::set_mat4`, optional `DepthTest::less` |

- `ecs::World` needs RTTI and blocks structural edits (`create`, `destroy`, `emplace`, `remove`) or nested queries while `each` is running; reacquire component pointers after structural changes.

Design notes are in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), demos in [examples/](examples/), and tests in [tests/](tests/).
