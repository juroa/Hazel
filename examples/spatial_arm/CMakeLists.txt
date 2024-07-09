add_executable(spatial_arm main.cpp)
archetra_enable_warnings(spatial_arm)
target_link_libraries(spatial_arm PRIVATE Archetra::Spatial)
