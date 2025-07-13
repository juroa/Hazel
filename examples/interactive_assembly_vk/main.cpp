#include "cube.hpp"
#include "surface.hpp"
#include "triangle.hpp"
#include "assembly.hpp"
#include "hierarchy.hpp"

#include <archetra/math/math.hpp>
#include <archetra/platform_glfw/window.hpp>

#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace math = archetra::math;
namespace platform = archetra::platform;
namespace vk = archetra::render_vk;

void run(demo::Validation& validation)
{
    demo::select_loader();
    platform::Session session;
    platform::Window window(session, 960, 640,
        "Archetra VK | A/D base   W/S shoulder   Up/Down elbow   Left attach/detach   Right turn   R reset", platform::ClientApi::none);
    demo::WindowSurface surface(window, validation);
    vk::Renderer renderer(surface.borrow(), triangle::shaders());
    const vk::Mesh mesh(renderer, demo::cube_vertices());
    std::vector<vk::Draw> draws;
    const auto view = math::look_at({-0.8f, 3.7f, 8.1f}, {-0.35f, 1.35f, 0.25f}, {0, 1, 0});
    if (!view)
        throw std::runtime_error("Invalid camera basis");

    assembly::Assembly arm;
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    while (!window.should_close()) {
        session.poll_events();
        if (window.should_close())
            break;

        const auto [width, height] = window.framebuffer_size();
        const auto extent = renderer.prepare({std::uint32_t(width), std::uint32_t(height)});
        if (!extent) {
            session.wait_events();
            last = Clock::now();
            continue;
        }

        using platform::Key;
        const assembly::Held held{
            window.key_down(Key::a), window.key_down(Key::d),
            window.key_down(Key::w), window.key_down(Key::s),
            window.key_down(Key::up), window.key_down(Key::down)};
        const assembly::Presses presses{
            window.take_key_press(Key::r), window.take_key_press(Key::left),
            window.take_key_press(Key::right)};
        const auto now = Clock::now();
        arm.advance(std::chrono::duration<double>(now - last).count(), held, presses);
        last = now;

        const auto snapshot = hierarchy::world_transforms(arm.world);
        const auto projection = math::perspective(0.83f, float(extent->width) / float(extent->height), 0.15f, 50);
        if (!projection)
            throw std::runtime_error("Invalid perspective projection");
        const auto clip_from_world = demo::vulkan_from_gl * *projection * *view;
        draws.clear();
        for (std::size_t i = 0; i < snapshot.entities.size(); ++i) {
            if (!arm.world.has<assembly::Renderable>(snapshot.entities[i]))
                continue;
            draws.push_back({mesh, (clip_from_world * snapshot.transforms[i]).elements});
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
        std::cerr << "interactive_assembly_vk: " << error.what() << '\n';
        return 1;
    }
}
