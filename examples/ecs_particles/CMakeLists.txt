add_executable(ecs_particles main.cpp)
archetra_enable_warnings(ecs_particles)
target_link_libraries(ecs_particles PRIVATE Archetra::ECS)
