add_executable(hello_triangle main.cpp)
archetra_enable_warnings(hello_triangle)
target_compile_features(hello_triangle PRIVATE cxx_std_20)
target_link_libraries(hello_triangle PRIVATE Archetra::PlatformGLFW Archetra::RenderGL)
