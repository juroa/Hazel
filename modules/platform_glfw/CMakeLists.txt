include(FetchContent)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)
set(GLFW_INSTALL OFF)
set(GLFW_LIBRARY_TYPE STATIC)
FetchContent_Declare(glfw
    URL https://codeload.github.com/glfw/glfw/tar.gz/refs/tags/3.4
    URL_HASH SHA256=c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01
)
FetchContent_MakeAvailable(glfw)

add_library(archetra_platform_glfw STATIC src/window.cpp)
add_library(Archetra::PlatformGLFW ALIAS archetra_platform_glfw)
archetra_enable_warnings(archetra_platform_glfw)
target_compile_features(archetra_platform_glfw PUBLIC cxx_std_20)
target_include_directories(archetra_platform_glfw PUBLIC include)
target_link_libraries(archetra_platform_glfw PRIVATE glfw)
