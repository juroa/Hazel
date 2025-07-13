if(NOT TARGET Vulkan::glslc)
    message(FATAL_ERROR "Vulkan window examples and checks require glslc")
endif()

foreach(stage IN ITEMS vert frag)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/triangle.${stage}")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/triangle.${stage}.inc")
    add_custom_command(OUTPUT "${output}"
        COMMAND Vulkan::glslc --target-env=vulkan1.3 -c -mfmt=num "${input}" -o "${output}"
        DEPENDS "${input}" Vulkan::glslc VERBATIM)
    list(APPEND triangle_shaders "${output}")
endforeach()

# Compile application glue and generated arrays once for all Vulkan windows.
add_library(triangle_vk_support OBJECT ../vulkan/surface.cpp triangle.cpp ${triangle_shaders})
archetra_enable_warnings(triangle_vk_support)
target_include_directories(triangle_vk_support PUBLIC . ../vulkan PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(triangle_vk_support PUBLIC Archetra::PlatformGLFW Archetra::RenderVK glfw)

if(ARCHETRA_BUILD_EXAMPLES)
    add_executable(hello_triangle_vk main.cpp)
    archetra_enable_warnings(hello_triangle_vk)
    target_link_libraries(hello_triangle_vk PRIVATE triangle_vk_support)
endif()
