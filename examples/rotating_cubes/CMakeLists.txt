add_executable(rotating_cubes main.cpp)
archetra_enable_warnings(rotating_cubes)
target_compile_features(rotating_cubes PRIVATE cxx_std_20)
target_link_libraries(rotating_cubes PRIVATE Archetra::Math Archetra::PlatformGLFW Archetra::RenderGL)
