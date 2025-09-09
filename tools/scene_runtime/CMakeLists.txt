add_library(scene_runtime STATIC instance.cpp ../../examples/ecs_hierarchy/hierarchy.cpp)
archetra_enable_warnings(scene_runtime)
target_include_directories(scene_runtime PUBLIC . PRIVATE ../../examples/ecs_hierarchy)
target_link_libraries(scene_runtime PUBLIC Archetra::Scene Archetra::ECS)
