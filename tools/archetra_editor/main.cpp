#include "panels.hpp"
#include "../gl_cube.hpp"
#include "../scene_view.hpp"

#include <archetra/platform_glfw/native.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace editor {
namespace gl = render_gl;
namespace ui = ImGui;

struct Interface {
    bool glfw{}, opengl{};

    void start(GLFWwindow* window)
    {
        IMGUI_CHECKVERSION();
        ui::CreateContext();
        ui::GetIO().IniFilename = nullptr;
        auto& style = ui::GetStyle();
        style.FontSizeBase = 13;
        style.WindowPadding = {14, 12};
        style.FramePadding = {12, 8};
        style.ItemSpacing = {8, 7};
        style.FrameRounding = style.ChildRounding = style.PopupRounding = 4;
        style.Colors[ImGuiCol_WindowBg] = {0.095f, 0.12f, 0.16f, 1};
        style.Colors[ImGuiCol_ChildBg] = {0.071f, 0.09f, 0.12f, 1};
        style.Colors[ImGuiCol_TitleBgActive] = {0.1f, 0.25f, 0.27f, 1};
        style.Colors[ImGuiCol_Button] = {0.17f, 0.22f, 0.28f, 1};
        style.Colors[ImGuiCol_Header] = {0.12f, 0.32f, 0.33f, 1};
        style.Colors[ImGuiCol_ButtonHovered] = style.Colors[ImGuiCol_HeaderHovered] = {0.18f, 0.46f, 0.45f, 1};
        glfw = ImGui_ImplGlfw_InitForOpenGL(window, true);
        if (!glfw)
            throw std::runtime_error("ImGui GLFW initialization failed");
        opengl = ImGui_ImplOpenGL3_Init("#version 330 core");
        if (!opengl)
            throw std::runtime_error("ImGui OpenGL initialization failed");
    }

    ~Interface()
    {
        if (opengl)
            ImGui_ImplOpenGL3_Shutdown();
        if (glfw)
            ImGui_ImplGlfw_Shutdown();
        if (ui::GetCurrentContext())
            ui::DestroyContext();
    }
};

struct Viewport {
    gl::Mesh mesh = scene_view::cube();
    gl::Program normal = scene_view::program();
    gl::Program selected = gl::Program::from_glsl(scene_view::vertex, R"(#version 330 core
in float shade;
out vec4 pixel;
void main() { pixel = vec4(vec3(1, 0.68, 0.31) * shade, 1); })");
};

struct Camera : scene_view::Camera {
    bool dragging{};

    void update(Layout& layout, bool focused, bool modal)
    {
        const auto& io = ui::GetIO();
        if (!focused || modal) {
            dragging = false;
            return;
        }
        if (!io.WantCaptureKeyboard) {
            layout.reset |= ui::IsKeyPressed(ImGuiKey_R, false);
            layout.focus |= ui::IsKeyPressed(ImGuiKey_F, false);
        }
        if (layout.reset)
            *this = {};
        const auto mouse = io.MousePos;
        const bool inside = mouse.x >= 0 && mouse.x < layout.right &&
                            mouse.y >= layout.top && mouse.y < io.DisplaySize.y;
        if (!io.MouseDown[0] || io.WantCaptureMouse)
            dragging = false;
        if (inside && !io.WantCaptureMouse) {
            if (ui::IsMouseClicked(0))
                dragging = true;
            distance = std::clamp(distance * std::exp(-io.MouseWheel * 0.13f), 0.3f, 500.f);
        }
        if (dragging && !ui::IsMouseClicked(0)) {
            yaw -= io.MouseDelta.x * 0.008f;
            pitch = std::clamp(pitch + io.MouseDelta.y * 0.008f, -1.5f, 1.5f);
        }
    }
};

std::string render(const Editor& editor, Camera& camera, const Viewport& viewport,
                   Layout layout, platform::FramebufferSize framebuffer)
{
    const auto size = ui::GetIO().DisplaySize;
    const int width = pixel_edge(layout.right, size.x, framebuffer.width);
    const int height = framebuffer.height - pixel_edge(layout.top, size.y, framebuffer.height);
    constexpr gl::ClearColor clear{0.055f, 0.07f, 0.10f, 1};
    if (!width || !height) {
        (void)gl::begin_frame(framebuffer.width, framebuffer.height, clear);
        return {};
    }
    (void)gl::begin_frame(width, height, clear, gl::DepthTest::less);
    const auto objects = editor.document.objects();
    const auto worlds = editor.document.world_transforms();
    if (layout.focus && editor.selection) {
        const auto& m = worlds[editor.document.find(*editor.selection) - objects.data()];
        camera.target = {m(0,3), m(1,3), m(2,3)};
    }
    const auto clip = camera.clip(float(width) / float(height));
    if (!clip || !scene_view::finite(*clip))
        return "Camera cannot represent this view. Press R to reset.";
    std::string warning;
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const auto& object = objects[i];
        if (!object.mesh)
            continue;
        if (*object.mesh != "cube") {
            if (warning.empty())
                warning = "Unsupported mesh on #" + std::to_string(object.id.value) + "  " + *object.mesh;
            continue;
        }
        const auto matrix = *clip * worlds[i];
        if (!scene_view::finite(matrix)) {
            warning = "Clip transform out of range for #" + std::to_string(object.id.value);
            continue;
        }
        const auto& program = object.id == editor.selection ? viewport.selected : viewport.normal;
        program.set_mat4("clipFromLocal", matrix.elements);
        gl::draw(program, viewport.mesh);
    }
    return warning;
}

void run()
{
    platform::Session session;
    platform::Window window(session, 1200, 760, "Archetra | Scene Editor");
    window.make_current();
    auto* handle = native_handle(window);
    gl::initialize(platform::get_gl_proc_address);
    Viewport viewport;
    Interface interface;
    interface.start(handle);
    Editor editor;
    Camera camera;
    while (!editor.done) {
        session.poll_events();
        if (window.should_close()) {
            glfwSetWindowShouldClose(handle, GLFW_FALSE);
            editor.begin(Edit::close);
            if (editor.draft.edit == Edit::close && !editor.dirty)
                break;
            if (glfwGetWindowAttrib(handle, GLFW_ICONIFIED))
                glfwRestoreWindow(handle);
        }
        const auto framebuffer = window.framebuffer_size();
        int width{}, height{};
        glfwGetWindowSize(handle, &width, &height);
        if (!framebuffer.width || !framebuffer.height || !width || !height) {
            camera.dragging = false;
            session.wait_events();
            continue;
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ui::NewFrame();
        const auto generation = editor.generation;
        const bool pending = editor.draft.edit != Edit::none;
        auto layout = panels(editor);
        if (editor.generation != generation)
            camera = {};
        camera.update(layout, glfwGetWindowAttrib(handle, GLFW_FOCUSED) != 0,
                      pending || editor.draft.edit != Edit::none);
        const auto warning = render(editor, camera, viewport, layout, framebuffer);
        viewport_labels(layout, warning, editor.document.objects().empty());
        ui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ui::GetDrawData());
        window.swap_buffers();
    }
}

} // namespace editor

int main()
{
    try {
        editor::run();
    } catch (const std::exception& error) {
        std::cerr << "archetra_editor: " << error.what() << '\n';
        return 1;
    }
}
