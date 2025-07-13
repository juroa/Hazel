#include "surface.hpp"
#include "triangle.hpp"

#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_vk/render.hpp>

#include <cstdint>
#include <exception>
#include <iostream>

namespace platform = archetra::platform;
namespace vk = archetra::render_vk;

void run(demo::Validation& validation)
{
    demo::select_loader();
    platform::Session session;
    platform::Window window(session, 800, 600, "Archetra | Vulkan triangle", platform::ClientApi::none);
    demo::WindowSurface surface(window, validation);
    vk::Renderer renderer(surface.borrow(), triangle::shaders());
    const vk::Mesh mesh(renderer, triangle::vertices);

    while (!window.should_close()) {
        session.poll_events();
        if (window.should_close())
            break;
        const auto [width, height] = window.framebuffer_size();
        if (!renderer.prepare({std::uint32_t(width), std::uint32_t(height)})) {
            session.wait_events();
            continue;
        }
        const vk::Draw draws[] = {triangle::draw(mesh)};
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
        std::cerr << "hello_triangle_vk: " << error.what() << '\n';
        return 1;
    }
}
