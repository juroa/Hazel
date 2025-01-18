add_executable(scene_roundtrip main.cpp)
archetra_enable_warnings(scene_roundtrip)
target_link_libraries(scene_roundtrip PRIVATE Archetra::Scene)
