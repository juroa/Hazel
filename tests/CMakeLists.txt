if(ARCHETRA_BUILD_RENDER_GL)
    add_executable(render_checks render_checks.cpp)
    archetra_enable_warnings(render_checks)
    target_link_libraries(render_checks PRIVATE Archetra::RenderGL)
    add_test(NAME render_checks COMMAND render_checks)
endif()

if(ARCHETRA_BUILD_PLATFORM_GLFW AND ARCHETRA_BUILD_RENDER_GL)
    add_executable(graphics_checks graphics_checks.cpp)
    archetra_enable_warnings(graphics_checks)
    # Link glfw directly to post wakeup events during window checks.
    target_link_libraries(graphics_checks PRIVATE Archetra::PlatformGLFW Archetra::RenderGL glfw)
    # Inspect native driver state with the same glad table already in RenderGL.
    target_include_directories(graphics_checks PRIVATE ../third_party/glad/include)
    add_test(NAME graphics_checks COMMAND graphics_checks)
    set_tests_properties(graphics_checks PROPERTIES LABELS graphics TIMEOUT 30)
endif()
