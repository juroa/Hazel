include(FetchContent)
FetchContent_Declare(imgui
    URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.92.5
    URL_HASH SHA256=0eb50fe9aeba1a51f96b5843c7f630a32ed2e9362d693c61b87e4fa870cf826d
)
FetchContent_MakeAvailable(imgui)
set(ui "${imgui_SOURCE_DIR}")
add_library(editor_imgui STATIC
    ${ui}/imgui.cpp ${ui}/imgui_draw.cpp ${ui}/imgui_tables.cpp ${ui}/imgui_widgets.cpp
    ${ui}/misc/cpp/imgui_stdlib.cpp
    ${ui}/backends/imgui_impl_glfw.cpp ${ui}/backends/imgui_impl_opengl3.cpp)
target_include_directories(editor_imgui SYSTEM PUBLIC ${ui} ${ui}/backends)
target_compile_definitions(editor_imgui PUBLIC IMGUI_USE_WCHAR32)
target_link_libraries(editor_imgui PRIVATE glfw ${CMAKE_DL_LIBS})

find_package(OpenGL REQUIRED)
add_executable(archetra_editor main.cpp panels.cpp inspector.cpp editing.cpp workspace.cpp
    appearance.cpp viewport.cpp navigation.cpp)
if(WIN32)
    target_link_libraries(archetra_editor PRIVATE dwrite)
endif()
archetra_enable_warnings(archetra_editor)
target_link_libraries(archetra_editor PRIVATE
    Archetra::Scene Archetra::PlatformGLFW Archetra::RenderGL glfw editor_imgui OpenGL::GL)
if(ARCHETRA_BUILD_ECS)
    target_link_libraries(archetra_editor PRIVATE scene_runtime)
    target_compile_definitions(archetra_editor PRIVATE ARCHETRA_EDITOR_PLAY)
endif()

if(ARCHETRA_BUILD_TESTS)
    add_executable(editor_checks ../../tests/editor_checks.cpp editing.cpp workspace.cpp)
    archetra_enable_warnings(editor_checks)
    target_include_directories(editor_checks PRIVATE .)
    target_link_libraries(editor_checks PRIVATE Archetra::Scene)
    add_test(NAME editor_checks COMMAND editor_checks "${CMAKE_CURRENT_BINARY_DIR}/editor-files")
endif()
