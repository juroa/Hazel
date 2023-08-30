# Dependencies

## PlatformGLFW

[PlatformGLFW](../modules/platform_glfw/CMakeLists.txt) pulls [GLFW 3.3.8](https://github.com/glfw/glfw/releases/tag/3.3.8) (`f30f42e05f11e5fc62483e513b0488d5bceeab7d9c5da0ffe2252ad81816c713`) with CMake `FetchContent` as a static library (examples, tests, and docs disabled). License: [zlib/libpng](https://github.com/glfw/glfw/blob/3.3.8/LICENSE.md).

For offline builds, point CMake at a local checkout:

```sh
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_GLFW=/path/to/glfw-3.3.8
```

## RenderGL

[third_party/glad](../third_party/glad) bundles an OpenGL 3.3 core loader generated with [glad 2.0.4](https://pypi.org/project/glad2/2.0.4/) so normal builds don't need Python. To regenerate it:

```sh
python -m glad --api="gl:core=3.3" --extensions="" --out-path third_party/glad c
```

Upstream notices are in [third_party/glad/LICENSE](../third_party/glad/LICENSE) and [Apache-2.0.txt](../third_party/glad/Apache-2.0.txt).
