cmake_minimum_required(VERSION 3.27)
project(ArchetraConsumer LANGUAGES CXX)

add_subdirectory(../.. archetra-build)

if(TARGET Archetra::PlatformGLFW AND TARGET Archetra::RenderGL)
    add_executable(consumer_triangle ../../examples/hello_triangle/main.cpp)
    target_link_libraries(consumer_triangle PRIVATE Archetra::PlatformGLFW Archetra::RenderGL)
endif()
