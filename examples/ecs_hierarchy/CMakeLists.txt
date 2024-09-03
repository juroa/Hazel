add_executable(ecs_hierarchy main.cpp hierarchy.cpp)
archetra_enable_warnings(ecs_hierarchy)
target_link_libraries(ecs_hierarchy PRIVATE Archetra::ECS Archetra::Spatial)
