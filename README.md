# Archetra

[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](docs/ARCHITECTURE.md) [![CMake 3.27+](https://img.shields.io/badge/CMake-3.27%2B-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt) [![OpenGL 3.3 Core](https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white)](modules/render_gl/include/archetra/render_gl/render.hpp) [![GLFW 3.3.8](https://img.shields.io/badge/GLFW-3.3.8-24292E)](docs/DEPENDENCIES.md)<br>
[![3D Math](https://img.shields.io/badge/Math-Column--Major_3D-3B5998)](modules/math/include/archetra/math/math.hpp) [![Archetype ECS](https://img.shields.io/badge/ECS-Archetype_Storage-2E7D32)](modules/ecs/include/archetra/ecs/world.hpp) [![Spatial Solver](https://img.shields.io/badge/Spatial-Keep_World_Solver-00796B)](modules/spatial/include/archetra/spatial/spatial.hpp) [![Scene Format v1](https://img.shields.io/badge/Scene-UTF--8_v1-5D4037)](docs/ARCHITECTURE.md#scene-file-format)

Modular C++20 libraries for scene documents, transform hierarchies, archetype ECS, 3D math, GLFW windowing, and OpenGL 3.3 rendering.

## Build

Needs CMake 3.27+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.3.8 is fetched automatically (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/interactive_assembly/interactive_assembly
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or disable `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for CPU-only builds.

## Usage

```cmake
cmake_minimum_required(VERSION 3.27)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::Scene)
```

```cpp
#include <archetra/scene/scene.hpp>
#include <cstdio>

int main()
{
    namespace math = archetra::math;
    namespace scene = archetra::scene;
    using archetra::spatial::ReparentMode;

    scene::Document doc;
    const auto rail = doc.create("Rail", math::translation({10.f, 0.f, 0.f}));
    const auto block = doc.create("Block", math::translation({2.f, 0.f, 0.f}), rail, "cube");
    doc.reparent(block, std::nullopt, ReparentMode::keep_world);
    doc.save("demo.scene");

    const auto loaded = scene::Document::load("demo.scene");
    const auto worlds = loaded.world_transforms();
    std::printf("objects=%zu, block id=%llu, world x=%.1f\n",
                loaded.objects().size(),
                static_cast<unsigned long long>(loaded.find(block)->id.value),
                worlds[1](0, 3));
}
```

Output: `objects=2, block id=2, world x=12.0`. When pulled in with `add_subdirectory`, examples and tests stay off ([tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::Scene` | `ARCHETRA_BUILD_SCENE` | [scene.hpp](modules/scene/include/archetra/scene/scene.hpp) | Editable `Document`, sorted `ObjectId`s, UTF-8 v1 [`.scene` files](docs/ARCHITECTURE.md#scene-file-format) |
| `Archetra::Spatial` | `ARCHETRA_BUILD_SPATIAL` | [spatial.hpp](modules/spatial/include/archetra/spatial/spatial.hpp) | Forest validation, world transforms, `keep_local` and `keep_world` reparent |
| `Archetra::ECS` | `ARCHETRA_BUILD_ECS` | [world.hpp](modules/ecs/include/archetra/ecs/world.hpp), [entity.hpp](modules/ecs/include/archetra/ecs/entity.hpp) | Single-threaded archetype `World`, generational `Entity`, typed `each` |
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | GLFW session, GL 3.3 window, held and latched key input |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | 2D and 3D `Mesh`, `Program::set_mat4`, optional `DepthTest::less` |

More on module boundaries and the `.scene` wire format in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Demos live under [examples/](examples/) (including [scene_roundtrip](examples/scene_roundtrip/main.cpp)) and tests under [tests/](tests/).
