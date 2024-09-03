add_executable(interactive_assembly main.cpp assembly.cpp ../ecs_hierarchy/hierarchy.cpp)
archetra_enable_warnings(interactive_assembly)
target_include_directories(interactive_assembly PRIVATE ../ecs_hierarchy)
target_link_libraries(interactive_assembly PRIVATE
    Archetra::Math Archetra::ECS Archetra::Spatial Archetra::PlatformGLFW Archetra::RenderGL)
