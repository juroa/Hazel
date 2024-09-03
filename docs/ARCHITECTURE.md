# Architecture

Archetra is split into small C++20 static libraries instead of one big engine runtime. Your executable owns `main`, the window, and the frame loop, and only links what it uses. Any module can be turned off with its `ARCHETRA_BUILD_<NAME>` CMake option.

| Target | Option | Dependencies |
|---|---|---|
| [Archetra::PlatformGLFW](../modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | `ARCHETRA_BUILD_PLATFORM_GLFW` | GLFW 3.3.8 |
| [Archetra::RenderGL](../modules/render_gl/include/archetra/render_gl/render.hpp) | `ARCHETRA_BUILD_RENDER_GL` | Bundled glad (OpenGL 3.3 core) |
| [Archetra::Math](../modules/math/include/archetra/math/math.hpp) | `ARCHETRA_BUILD_MATH` | C++20 stdlib |
| [Archetra::ECS](../modules/ecs/include/archetra/ecs/world.hpp) | `ARCHETRA_BUILD_ECS` | C++20 stdlib (RTTI) |
| [Archetra::Spatial](../modules/spatial/include/archetra/spatial/spatial.hpp) | `ARCHETRA_BUILD_SPATIAL` | `Archetra::Math` |

## Windowing and OpenGL

`RenderGL` does not depend on GLFW, so it can sit inside any context host. Create `platform::Session` and `platform::Window` on the main thread, call `window.make_current()`, and pass `platform::get_gl_proc_address` to `render_gl::initialize`.

`Program` and `Mesh` are move-only wrappers around GL handles; shader strings and vertex spans are only read during the constructor call. Pass `window.framebuffer_size()` (in pixels) to `begin_frame` (see [hello_triangle](../examples/hello_triangle/main.cpp)). When minimized (`0x0`), `begin_frame` returns `false` without calling GL so the loop can sleep in `wait_events()`. Destroy GPU objects before tearing down `Window` and `Session`.

## Math and Fixed-Step Input

`Math` is right-handed (`+X` right, `+Y` up, camera looking down `-Z`), angles in radians, column-major `Mat4` indexed as `m(row, col)` (`clip = proj * view * model * p`). `perspective` maps view space to OpenGL NDC `[-1, 1]` and returns `std::nullopt` on bad inputs. [rotating_cubes](../examples/rotating_cubes/main.cpp) draws a shared cube mesh with a per-object `clipFromLocal` uniform and `DepthTest::less`.

`Window::key_down` checks held keys, while `take_key_press` drains a latched key-down once so short taps between ticks do not get missed or double-counted. [collect_squares](../examples/collect_squares/game.cpp) runs a 60 Hz accumulator (0.25 s clamp, max 8 steps per frame).

## Entity Component System

[World](../modules/ecs/src/world.cpp) is a single-threaded archetype store. An [Entity](../modules/ecs/include/archetra/ecs/entity.hpp) packs a slot index and a generation counter so recycled slots reject old handles. Archetypes are keyed by sorted `std::type_index` lists with dense `std::vector<T>` columns.

Adding or removing a component reserves space in the target table before moving rows across, so failed allocations do not corrupt live entities. Structural calls (`create`, `destroy`, `emplace`, `remove`) can move rows and are blocked while `each<...>()` is running; queue them up and apply after the query (see [ecs_particles](../examples/ecs_particles/main.cpp)).

## Spatial Hierarchies

`Spatial` works on a flat `std::span<const spatial::Node>` (parent index or `no_parent`, plus an affine `Mat4`) without tying transforms to a node base class or to `ECS`. `compute_world_transforms` walks parents before children iteratively, rejects cycles, and returns world matrices in input order.

`reparented_node` returns an updated `Node` without touching the input span. `keep_local` leaves the local matrix alone; `keep_world` solves for a new local matrix in `double` with partial-pivoting Gauss-Jordan ([spatial.cpp](../modules/spatial/src/spatial.cpp)) and throws `std::domain_error` if the new parent is singular or too ill-conditioned to hold the world pose in `float`.

## Using ECS and Spatial Together

`ECS` and `Spatial` do not link each other. [hierarchy.cpp](../examples/ecs_hierarchy/hierarchy.cpp) bridges them with a small `SpatialTransform` component (`Mat4 local` + `std::optional<Entity> parent`), mapping live entities to temporary `NodeIndex` slots when building a snapshot. [interactive_assembly](../examples/interactive_assembly/assembly.cpp) runs a 60 Hz jointed arm and uses `keep_world` reparenting to grab and release a block in place.
