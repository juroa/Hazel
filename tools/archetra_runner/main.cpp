#include "instance.hpp"
#include "frame_clock.hpp"
#include "../scene_view.hpp"

#include <archetra/platform_glfw/window.hpp>
#ifdef RUNNER_GL
#include "../gl_cube.hpp"
#endif
#ifdef RUNNER_VK
#include "cube.hpp"
#include "surface.hpp"
#include "triangle.hpp"
#endif

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace archetra;
using scene_runtime::Instance;

math::Mat4 checked_clip(const math::Mat4& clip, const scene_runtime::CubePose& cube)
{
    const auto result = clip * cube.world;
    if (!scene_view::finite(result))
        throw std::runtime_error("Clip transform out of range for ID " + std::to_string(cube.id.value));
    return result;
}

#ifdef RUNNER_GL
void run_gl(Instance& instance)
{
    namespace gl = render_gl;
    platform::Session session;
    platform::Window window(session, 960, 640, "Archetra | GL");
    window.make_current();
    gl::initialize(platform::get_gl_proc_address);
    const auto mesh = scene_view::cube();
    const auto program = scene_view::program();
    scene_runtime::FrameClock clock;
    while (!window.should_close()) {
        session.poll_events();
        if (window.should_close())
            break;
        const auto [width, height] = window.framebuffer_size();
        if (!width || !height) {
            clock.suspend();
            session.wait_events();
            continue;
        }
        instance.advance(clock.elapsed());
        const auto clip = scene_view::Camera{}.clip(float(width) / float(height)).value();
        (void)gl::begin_frame(width, height, {0.055f, 0.07f, 0.10f, 1}, gl::DepthTest::less);
        for (const auto& cube : instance.cubes()) {
            program.set_mat4("clipFromLocal", checked_clip(clip, cube).elements);
            gl::draw(program, mesh);
        }
        window.swap_buffers();
    }
}
#endif

#ifdef RUNNER_VK
void run_vk(Instance& instance, demo::Validation& validation)
{
    namespace vk = render_vk;
    demo::select_loader();
    platform::Session session;
    platform::Window window(session, 960, 640, "Archetra | VK", platform::ClientApi::none);
    demo::WindowSurface surface(window, validation);
    vk::Renderer renderer(surface.borrow(), triangle::shaders());
    const vk::Mesh mesh(renderer, demo::cube_vertices());
    std::vector<vk::Draw> draws;
    scene_runtime::FrameClock clock;
    while (!window.should_close()) {
        session.poll_events();
        if (window.should_close())
            break;
        const auto [width, height] = window.framebuffer_size();
        const auto extent = renderer.prepare({std::uint32_t(width), std::uint32_t(height)});
        if (!extent) {
            clock.suspend();
            session.wait_events();
            continue;
        }
        instance.advance(clock.elapsed());
        const float aspect = float(extent->width) / float(extent->height);
        const auto clip = demo::vulkan_from_gl * scene_view::Camera{}.clip(aspect).value();
        draws.clear();
        for (const auto& cube : instance.cubes())
            draws.push_back({mesh, checked_clip(clip, cube).elements});
        (void)renderer.present(triangle::background, draws);
    }
}
#endif
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
    try {
        using std::filesystem::path;
        constexpr auto usage = "Usage: archetra_runner <scene-path> gl | vk [--validate | --sync]";
        if (argc < 3 || argc > 4 || !*argv[1])
            throw std::invalid_argument(usage);
        const auto backend = path(argv[2]).u8string();
        if (backend == u8"gl" && argc == 3) {
#ifdef RUNNER_GL
            Instance instance(scene::Document::load(argv[1]));
            run_gl(instance);
#else
            throw std::invalid_argument("GL backend unavailable in this build");
#endif
        } else if (backend == u8"vk") {
            const auto flag = argc == 4 ? path(argv[3]).u8string() : u8"";
            if (argc == 4 && flag != u8"--sync" && flag != u8"--validate")
                throw std::invalid_argument(usage);
#ifdef RUNNER_VK
            demo::Validation validation(1, nullptr);
            if (argc == 4)
                validation.mode = flag == u8"--sync" ? demo::Validation::sync : demo::Validation::core;
            Instance instance(scene::Document::load(argv[1]));
            run_vk(instance, validation);
            if (validation.failed)
                throw std::runtime_error("Vulkan validation failed");
#else
            throw std::invalid_argument("VK backend unavailable in this build");
#endif
        } else {
            throw std::invalid_argument(usage);
        }
    } catch (const std::exception& error) {
        std::cerr << "archetra_runner: " << error.what() << '\n';
        return 1;
    }
}
