#include "panels.hpp"

#include "viewport.hpp"

#include <archetra/platform_glfw/native.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <iostream>
#include <stdexcept>

namespace editor {
namespace gl = render_gl;
namespace ui = ImGui;

struct Interface {
    bool glfw{}, opengl{};

    void start(GLFWwindow* window, Appearance& appearance)
    {
        IMGUI_CHECKVERSION();
        ui::CreateContext();
        ui::GetIO().IniFilename = nullptr;
        appearance.load_fonts();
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

std::string render(const Editor& editor, const Camera& camera, const Viewport& viewport,
                   std::span<const math::Mat4> worlds, float aspect, bool guides)
{
    const auto clip = camera.clip(aspect);
    if (!clip || !scene_view::finite(*clip))
        return "Camera cannot represent this view. Press R to reset.";
    std::string warning;
    const auto draw = [&](ObjectId id, const math::Mat4& world) {
        const auto matrix = *clip * world;
        if (!scene_view::finite(matrix)) {
            warning = "Clip transform out of range for #" + std::to_string(id.value);
            return;
        }
        viewport.draw(matrix, id == editor.selection);
    };
    const auto objects = editor.document.objects();
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const auto& object = objects[i];
        if (!object.mesh)
            continue;
        if (*object.mesh == "cube")
            draw(object.id, worlds[i]);
        else if (warning.empty())
            warning = "Unsupported mesh on #" + std::to_string(object.id.value) + "  " + *object.mesh;
    }
    if (guides)
        viewport.guides(*clip);
    return warning;
}

void run()
{
    platform::Session session;
    platform::Window window(session, 1280, 820, "Archetra | Scene Editor");
    window.make_current();
    auto* handle = native_handle(window);
    gl::initialize(platform::get_gl_proc_address);
    Viewport viewport;
    Interface interface;
    Workspace workspace;
    interface.start(handle, workspace.appearance);
    Navigation navigation;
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
            navigation = {};
            workspace.pressed.reset();
            session.wait_events();
            continue;
        }
        workspace.appearance.apply();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ui::NewFrame();
        const bool focused = glfwGetWindowAttrib(handle, GLFW_FOCUSED) != 0;
        const auto generation = editor.generation;
        const bool pending = editor.draft.edit != Edit::none;
        const bool popup = ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
        dialog(editor);
        if (editor.generation != generation)
            camera = {};

        // Dialogs have committed. The remaining controls may start a draft but cannot mutate the document.
        const auto worlds = editor.document.world_transforms();
        const auto size = ui::GetIO().DisplaySize;
        auto layout = workspace.columns.arrange(size.x, size.y, ui::GetFontSize());
        Actions actions;
        toolbar(editor, workspace, actions, layout.toolbar);
        panels(editor, workspace, layout, actions, focused, worlds);
        const auto area = viewport_pixels(layout.bodies[scene_panel], size.x, size.y, framebuffer.width, framebuffer.height);
        const bool suppress_input = pending || !focused;
        if (actions.reset && !suppress_input)
            camera = {};
        if (suppress_input || popup || actions.reset || !area || actions.arranging ||
            editor.draft.edit != Edit::none || ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
            navigation = {};
        else
            navigation.update(camera, layout.bodies[scene_panel], workspace, actions);
        if (!suppress_input && actions.focus && editor.selection) {
            const auto& m = worlds[editor.document.find(*editor.selection) - editor.document.objects().data()];
            camera.target = {m(0,3), m(1,3), m(2,3)};
        }

        std::string warning;
        if (area) {
            viewport.begin(area, workspace.appearance.dark);
            warning = render(editor, camera, viewport, worlds, float(area.width) / float(area.height),
                             workspace.grid);
            viewport.finish(framebuffer.width, framebuffer.height);
        } else {
            (void)gl::begin_frame(framebuffer.width, framebuffer.height, {});
        }
        overlays(workspace, layout, camera, editor.document.objects().empty(), warning);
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
