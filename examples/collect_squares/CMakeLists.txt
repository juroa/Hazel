add_executable(collect_squares main.cpp game.cpp)
archetra_enable_warnings(collect_squares)
target_compile_features(collect_squares PRIVATE cxx_std_20)
target_link_libraries(collect_squares PRIVATE Archetra::Math Archetra::PlatformGLFW Archetra::RenderGL)
