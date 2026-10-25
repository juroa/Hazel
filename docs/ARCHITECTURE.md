# Architecture

Archetra is split into small C++20 static libraries instead of one big engine runtime. Your executable owns `main`, the window, and the frame loop, and only links what it uses. Any module can be turned off with its `ARCHETRA_BUILD_<NAME>` CMake option.

| Target | Option | Dependencies |
|---|---|---|
| [Archetra::PlatformGLFW](../modules/platform_glfw/include/archetra/platform_glfw/window.hpp) | `ARCHETRA_BUILD_PLATFORM_GLFW` | GLFW 3.4 |
| [Archetra::RenderGL](../modules/render_gl/include/archetra/render_gl/render.hpp) | `ARCHETRA_BUILD_RENDER_GL` | Bundled glad (OpenGL 3.3 core) |
| [Archetra::Math](../modules/math/include/archetra/math/math.hpp) | `ARCHETRA_BUILD_MATH` | C++20 stdlib |
| [Archetra::ECS](../modules/ecs/include/archetra/ecs/world.hpp) | `ARCHETRA_BUILD_ECS` | C++20 stdlib (RTTI) |
| [Archetra::Spatial](../modules/spatial/include/archetra/spatial/spatial.hpp) | `ARCHETRA_BUILD_SPATIAL` | `Archetra::Math` |
| [Archetra::Scene](../modules/scene/include/archetra/scene/scene.hpp) | `ARCHETRA_BUILD_SCENE` | `Archetra::Spatial` |
| [Archetra::RenderVK](../modules/render_vk/include/archetra/render_vk/render.hpp) | `ARCHETRA_BUILD_RENDER_VK` | `Vulkan::Vulkan` |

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

## Scene Documents

`scene::Document` keeps an in-memory object list sorted by 64-bit `ObjectId` ([scene.hpp](../modules/scene/include/archetra/scene/scene.hpp)). Edits (`create`, `rename`, `set_mesh`, `set_local`, `reparent`, `erase_leaf`) check the resulting tree through `Spatial` before committing, so rejected calls leave the document untouched.

### Scene file format

[file.cpp](../modules/scene/src/file.cpp) reads and writes a line-based UTF-8 text format (v1, no BOM). Line 1 has the magic header, version, highest issued ID, and object count. Each following line has `id`, `parent_id` (`0` for roots), `mesh` (`-` if empty), the 12 affine row entries `m(0,0)..m(2,3)`, and the object name at the end:

```text
ArchetraScene 1 42 2
7 42 cube 1 0 0 2 0 1 0 0 0 0 1 0 Sliding block
42 0 - 1 0 0 10 0 1 0 0 0 0 1 0 Left rail
```

Children can appear before parents, names are 1-255 UTF-8 bytes without control characters, and mesh keys match `[A-Za-z][A-Za-z0-9_-]{0,63}` (max 10,000 objects, 1,024 bytes/line). `save` writes to a temporary file next to the target and renames it into place.

## Vulkan

`RenderVK` ([render.cpp](../modules/render_vk/src/render.cpp)) is a serial, one-frame-in-flight Vulkan 1.3 renderer. It uses dynamic rendering, `synchronization2`, a combined graphics and present queue, `VK_KHR_swapchain` + `VK_EXT_swapchain_maintenance1` (with `VK_KHR_get_surface_capabilities2` and `VK_EXT_surface_maintenance1` on the instance; see [surface.cpp](../examples/vulkan/surface.cpp)), `B8G8R8A8_UNORM` sRGB `FIFO` presentation, and a `D32_SFLOAT` depth buffer.

Open the window with `ClientApi::none`; the caller owns `VkInstance` and `VkSurfaceKHR`. Destroy meshes before `Renderer`, and `Renderer` before the surface. Call `prepare` each frame (`std::nullopt` when minimized) and then `present` with push-constant clip matrices ([vulkan/cube.hpp](../examples/vulkan/cube.hpp) flips Y and maps GL depth to `[0, 1]`). If a fence wait fails and GPU completion is uncertain, `RenderVK` calls `std::_Exit` instead of freeing resources that might still be in use.

## Scene Playback

[scene_runtime](../tools/scene_runtime/instance.cpp) copies a `scene::Document` into its own `ecs::World` (creating entities first so forward parent IDs wire up cleanly) and bobs root objects vertically (amplitude 0.5, 4 s period, 60 Hz step clock). [archetra_runner](../tools/archetra_runner/main.cpp) loads a `.scene` file and draws it through `RenderGL` or `RenderVK`.

## Visual Editor

[archetra_editor](../tools/archetra_editor/main.cpp) runs Dear ImGui over an OpenGL window and stages dialog edits in drafts ([editing.cpp](../tools/archetra_editor/editing.cpp)) before touching `scene::Document`. Transform edits scale existing local basis columns and apply parent-space X, Y, Z rotations so non-uniform scale or shear survives incremental tweaks.

[workspace.cpp](../tools/archetra_editor/workspace.cpp) handles the three movable and foldable panel columns and maps the center pane to pixel coordinates for an offset `glViewport`. Both the 3D [viewport](../tools/archetra_editor/viewport.cpp) and the [inspector](../tools/archetra_editor/inspector.cpp) read from one `world_transforms()` snapshot per frame.

When built with `ECS`, `Play` spins up a separate `scene_runtime::Instance` and camera from the in-memory document while hiding the side panels and grid. `Stop` drops the runtime world and puts the edited document, selection, and camera back.
