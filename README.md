<div align="center">
  <img src="docs/logo.svg" alt="Archetra" width="108">
  <h1>Archetra</h1>
  <p>
    <a href="docs/ARCHITECTURE.md"><img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20"></a>
    <a href="CMakeLists.txt"><img src="https://img.shields.io/badge/CMake-3.28%2B-064F8C?logo=cmake&logoColor=white" alt="CMake 3.28+"></a>
    <a href="modules/render_gl/include/archetra/render_gl/render.hpp"><img src="https://img.shields.io/badge/OpenGL-3.3_Core-5586A4?logo=opengl&logoColor=white" alt="OpenGL 3.3 Core"></a>
    <a href="docs/ARCHITECTURE.md#vulkan"><img src="https://img.shields.io/badge/Vulkan-1.3-AC162C?logo=vulkan&logoColor=white" alt="Vulkan 1.3"></a>
    <br>
    <a href="docs/DEPENDENCIES.md"><img src="https://img.shields.io/badge/GLFW-3.4-24292E" alt="GLFW 3.4"></a>
    <a href="docs/DEPENDENCIES.md#editor"><img src="https://img.shields.io/badge/Dear_ImGui-1.92.5-0D597F" alt="Dear ImGui 1.92.5"></a>
    <a href="modules/ecs/include/archetra/ecs/world.hpp"><img src="https://img.shields.io/badge/ECS-Archetype_Storage-2E7D32" alt="Archetype ECS"></a>
    <a href="tools/archetra_editor/main.cpp"><img src="https://img.shields.io/badge/Tool-Scene_Editor-00695C" alt="Scene Editor"></a>
  </p>
</div>

Modular C++20 libraries for 3D scenes, ECS, transforms, and OpenGL 3.3 and Vulkan 1.3 rendering, with a small ImGui scene editor and CLI runner.

![Archetra Scene Editor](docs/editor.jpg)

## Build

Needs CMake 3.28+, Ninja, C++20 and C compilers, and an OpenGL 3.3+ driver. GLFW 3.4 is fetched automatically (`-DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.4` offline; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/examples/interactive_assembly/interactive_assembly
```

Use `ctest --test-dir build -LE graphics` to skip windowed tests, or disable `ARCHETRA_BUILD_PLATFORM_GLFW` and `ARCHETRA_BUILD_RENDER_GL` for CPU-only builds. Pass `-DARCHETRA_BUILD_RENDER_VK=ON` if you have a [Vulkan 1.3+ SDK](docs/DEPENDENCIES.md#rendervk) (`glslc`) and [driver support](docs/ARCHITECTURE.md#vulkan).

## Editor and Runner

Both tools default to `OFF`. `ARCHETRA_BUILD_EDITOR=ON` pulls in [Dear ImGui 1.92.5](docs/DEPENDENCIES.md#editor) (`-DFETCHCONTENT_SOURCE_DIR_IMGUI=/path/to/imgui-1.92.5` offline):

```sh
cmake -S . -B build-tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DARCHETRA_BUILD_EDITOR=ON -DARCHETRA_BUILD_RUNNER=ON
cmake --build build-tools
./build-tools/tools/archetra_editor/archetra_editor
./build-tools/tools/archetra_runner/archetra_runner path/to/scene.scene gl
```

[archetra_editor](tools/archetra_editor/main.cpp) gives you a hierarchy tree, an OpenGL viewport (left-drag orbit, wheel zoom, right-drag + `WASDQE` fly, `F` focus, `R` reset, `G` grid and axes), a transform and reparent inspector, movable panels, and themes. When `ECS` is enabled, `Play` runs a throwaway runtime copy of the open scene so you can preview motion without touching unsaved edits; `Stop` puts the editor state back.

[archetra_runner](tools/archetra_runner/main.cpp) loads a `.scene` file read-only and runs the root-oscillation loop on `gl` or `vk` (`--validate` or `--sync`).

## Usage

```cmake
cmake_minimum_required(VERSION 3.28)
project(app LANGUAGES CXX)
add_subdirectory(path/to/Archetra archetra-build)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE Archetra::Scene Archetra::ECS)
```

```cpp
#include <archetra/ecs/world.hpp>
#include <archetra/scene/scene.hpp>
#include <cstdio>

struct Pose { archetra::math::Mat4 world; };

int main()
{
    namespace math = archetra::math;
    namespace scene = archetra::scene;

    scene::Document doc;
    const auto rail = doc.create("Rail", math::translation({10.f, 0.f, 0.f}));
    const auto cube = doc.create("Cube", math::translation({2.f, 0.f, 0.f}), rail, "cube");
    doc.reparent(cube, std::nullopt, archetra::spatial::ReparentMode::keep_world);
    doc.save("demo.scene");

    const auto loaded = scene::Document::load("demo.scene");
    const auto worlds = loaded.world_transforms();
    archetra::ecs::World runtime;
    std::size_t meshes = 0;
    for (std::size_t i = 0; i < loaded.objects().size(); ++i) {
        if (loaded.objects()[i].mesh == "cube") {
            const auto e = runtime.create();
            runtime.emplace<Pose>(e, worlds[i]);
            ++meshes;
        }
    }
    runtime.each<const Pose>([&](auto, const Pose& p) {
        std::printf("cubes=%zu, world x=%.1f\n", meshes, p.world(0, 3));
    });
}
```

Output: `cubes=1, world x=12.0`. Via `add_subdirectory`, examples and tests stay off ([tests/consumer/CMakeLists.txt](tests/consumer/CMakeLists.txt)).

## Libraries

| Target | Option | Header | Notes |
|---|---|---|---|
| `Archetra::Scene` | `ARCHETRA_BUILD_SCENE` | [scene.hpp](modules/scene/include/archetra/scene/scene.hpp) | Editable `Document`, sorted `ObjectId`s, UTF-8 v1 [`.scene` files](docs/ARCHITECTURE.md#scene-file-format) |
| `Archetra::Spatial` | `ARCHETRA_BUILD_SPATIAL` | [spatial.hpp](modules/spatial/include/archetra/spatial/spatial.hpp) | Forest validation, world transforms, `keep_local` and `keep_world` reparent |
| `Archetra::ECS` | `ARCHETRA_BUILD_ECS` | [world.hpp](modules/ecs/include/archetra/ecs/world.hpp), [entity.hpp](modules/ecs/include/archetra/ecs/entity.hpp) | Single-threaded archetype `World`, generational `Entity`, typed `each` |
| `Archetra::Math` | `ARCHETRA_BUILD_MATH` | [math.hpp](modules/math/include/archetra/math/math.hpp) | Right-handed `Vec3` and `Vec4`, column-major `Mat4`, `look_at`, `perspective` |
| `Archetra::PlatformGLFW` | `ARCHETRA_BUILD_PLATFORM_GLFW` | [window.hpp](modules/platform_glfw/include/archetra/platform_glfw/window.hpp), [native.hpp](modules/platform_glfw/include/archetra/platform_glfw/native.hpp) | `ClientApi::opengl` or `ClientApi::none` window, borrowed `GLFWwindow*`, keys |
| `Archetra::RenderGL` | `ARCHETRA_BUILD_RENDER_GL` | [render.hpp](modules/render_gl/include/archetra/render_gl/render.hpp) | GL 3.3 loader, 2D and 3D `Mesh`, `Program::set_mat4`, `DepthTest::less` |
| `Archetra::RenderVK` | `ARCHETRA_BUILD_RENDER_VK` | [render.hpp](modules/render_vk/include/archetra/render_vk/render.hpp), [native.hpp](modules/render_vk/include/archetra/render_vk/native.hpp) | Serial Vulkan 1.3 renderer, dynamic rendering, `FIFO` swapchain, depth |

More on module boundaries, `.scene` files, and Vulkan setup in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Standalone demos live under [examples/](examples/) and tests under [tests/](tests/).
