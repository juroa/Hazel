add_executable(interactive_assembly_vk main.cpp
    ../interactive_assembly/assembly.cpp ../ecs_hierarchy/hierarchy.cpp)
archetra_enable_warnings(interactive_assembly_vk)
target_include_directories(interactive_assembly_vk PRIVATE ../interactive_assembly ../ecs_hierarchy)
target_link_libraries(interactive_assembly_vk PRIVATE
    Archetra::Math Archetra::ECS Archetra::Spatial triangle_vk_support)
