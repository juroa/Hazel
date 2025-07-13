#include "../rotating_cubes/motion.hpp"
#include "cube.hpp"
#include "surface.hpp"
#include "triangle.hpp"
#include <archetra/math/math.hpp>
#include <archetra/platform_glfw/window.hpp>

#include <chrono>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace math = archetra::math;
namespace platform = archetra::platform;
namespace vk = archetra::render_vk;

void run(demo::Validation& validation)
{
    demo::select_loader();
    platform::Session session;
    platform::Window window(session, 1024, 680, "Archetra VK | Rotating Cubes", platform::ClientApi::none);
    demo::WindowSurface surface(window, validation);
    vk::Renderer renderer(surface.borrow(), triangle::shaders());
    const vk::Mesh mesh(renderer, demo::cube_vertices());
    std::vector<vk::Draw> draws;
    const auto view = math::look_at({0, 0.45f, 6.2f}, {0, 0, 0}, {0, 1, 0});
    if (!view)
        throw std::runtime_error("Invalid camera basis");

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    while (!window.should_close()) {
        session.poll_events();
        if (window.should_close())
            break;

        const auto [width, height] = window.framebuffer_size();
        const auto extent = renderer.prepare({std::uint32_t(width), std::uint32_t(height)});
        if (!extent) {
            session.wait_events();
            continue;
        }

        const float aspect = float(extent->width) / float(extent->height);
        const auto projection = math::perspective(std::numbers::pi_v<float> / 4, aspect, 0.1f, 50);
        if (!projection)
            throw std::runtime_error("Invalid perspective projection");

        const auto clip_from_world = demo::vulkan_from_gl * *projection * *view;
        draws.clear();
        const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
        for (const auto& cube : rotating_cubes::cubes) {
            draws.push_back({mesh, (clip_from_world * cube.model(seconds)).elements});
        }
        (void)renderer.present(triangle::background, draws);
    }
}

int main(int argc, char** argv)
{
    try {
        demo::Validation validation(argc, argv);
        run(validation);
        return validation.failed ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "rotating_cubes_vk: " << error.what() << '\n';
        return 1;
    }
}
