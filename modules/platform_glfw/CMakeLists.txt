include(FetchContent)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_INSTALL OFF)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(glfw
    URL https://codeload.github.com/glfw/glfw/tar.gz/refs/tags/3.3.8
    URL_HASH SHA256=f30f42e05f11e5fc62483e513b0488d5bceeab7d9c5da0ffe2252ad81816c713
)
FetchContent_MakeAvailable(glfw)

add_library(archetra_platform_glfw STATIC src/window.cpp)
add_library(Archetra::PlatformGLFW ALIAS archetra_platform_glfw)
archetra_enable_warnings(archetra_platform_glfw)
target_compile_features(archetra_platform_glfw PUBLIC cxx_std_20)
target_include_directories(archetra_platform_glfw PUBLIC include)
target_link_libraries(archetra_platform_glfw PRIVATE glfw)
