# Dependencies

## PlatformGLFW

[PlatformGLFW](../modules/platform_glfw/CMakeLists.txt) pulls [GLFW 3.4](https://github.com/glfw/glfw/releases/tag/3.4) (`c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01`) with CMake `FetchContent` as a static library (examples, tests, and docs disabled). License: [zlib/libpng](https://github.com/glfw/glfw/blob/3.4/LICENSE.md).

For offline builds, point CMake at a local checkout:

```sh
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.4
```

## RenderGL

[third_party/glad](../third_party/glad) bundles an OpenGL 3.3 core loader generated with [glad 2.0.8](https://pypi.org/project/glad2/2.0.8/) so normal builds don't need Python. To regenerate it:

```sh
python -m glad --api="gl:core=3.3" --extensions="" --out-path third_party/glad c
```

Upstream notices are in [third_party/glad/LICENSE](../third_party/glad/LICENSE) and [Apache-2.0.txt](../third_party/glad/Apache-2.0.txt).

## RenderVK

`ARCHETRA_BUILD_RENDER_VK` is `OFF` by default. Turning it on needs a [Vulkan 1.3+ SDK](https://vulkan.lunarg.com/) (`glslc` for build-time shader compilation, headers with the [required extensions](ARCHITECTURE.md#vulkan), and the Vulkan loader). Set `VULKAN_SDK` if CMake can't find it automatically. `--validate` and `--sync` also need `VK_LAYER_KHRONOS_validation`.

## Editor

`ARCHETRA_BUILD_EDITOR=ON` fetches [Dear ImGui v1.92.5](https://github.com/ocornut/imgui/releases/tag/v1.92.5) (`0eb50fe9aeba1a51f96b5843c7f630a32ed2e9362d693c61b87e4fa870cf826d`, [MIT](https://github.com/ocornut/imgui/blob/v1.92.5/LICENSE.txt)) in [tools/archetra_editor/CMakeLists.txt](../tools/archetra_editor/CMakeLists.txt). Offline flag: `-DFETCHCONTENT_SOURCE_DIR_IMGUI=/path/to/imgui-1.92.5`.

ImGui is compiled into a private target (`editor_imgui`) with `imgui_stdlib`, the GLFW and OpenGL3 backends, and `IMGUI_USE_WCHAR32`. None of the core libraries link ImGui.
