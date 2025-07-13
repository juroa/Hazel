#include "surface.hpp"
#include "triangle.hpp"

#include <archetra/platform_glfw/native.hpp>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include <stdexcept>
#include <utility>

namespace platform = archetra::platform;
namespace vk = archetra::render_vk;

void require(bool ok, const char* reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

template<class Error>
void rejects(auto operation)
{
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected operation to be rejected");
}

void run(demo::Validation& validation)
{
    demo::select_loader();
    platform::Session session;
    platform::Window window(session, 480, 320, "Vulkan checks", platform::ClientApi::none);
    auto* handle = native_handle(window);
    require(glfwGetWindowAttrib(handle, GLFW_CLIENT_API) == GLFW_NO_API, "Unexpected context");
    rejects<std::logic_error>([&] { window.make_current(); });
    rejects<std::logic_error>([&] { window.swap_buffers(); });
    require(glfwGetError(nullptr) == GLFW_NO_ERROR, "GL operation reached GLFW");

    demo::WindowSurface surface(window, validation);
    const auto pair = surface.borrow();
    rejects<std::invalid_argument>([&] { vk::Renderer partial(pair, {triangle::shaders().vertex, {}}); });
    vk::Renderer renderer(pair, triangle::shaders());
    const auto pixels = [&] {
        auto [w, h] = window.framebuffer_size();
        return vk::Extent{std::uint32_t(w), std::uint32_t(h)};
    };
    const auto clear = [&] { return renderer.present(triangle::background, {}); };
    rejects<std::logic_error>(clear);
    require(renderer.prepare(pixels()).has_value(), "Initial prepare");
    require(!renderer.prepare({0, 320}) && !renderer.prepare({480, 0}), "Zero extent");
    rejects<std::logic_error>(clear);
    glfwPostEmptyEvent();
    session.wait_events();

    rejects<std::invalid_argument>([&] { vk::Mesh empty(renderer, {}); });
    rejects<std::invalid_argument>([&] { vk::Mesh short_list(renderer, {triangle::vertices, 2}); });
    vk::Mesh original(renderer, triangle::vertices);
    vk::Mesh mesh(std::move(original));
    const auto invalid = [&](const vk::Mesh& bad) {
        require(renderer.prepare(pixels()).has_value(), "Prepare for invalid draw");
        const vk::Draw draws[] = {triangle::draw(mesh), triangle::draw(bad)};
        rejects<std::invalid_argument>([&] { (void)renderer.present(triangle::background, draws); });
        rejects<std::logic_error>(clear);
    };
    invalid(original);
    {
        vk::Renderer other(pair, triangle::shaders());
        invalid(vk::Mesh(other, triangle::vertices));
    }

    const auto frame = [&](std::span<const vk::Draw> draws) {
        for (int attempt = 0; attempt < 10; ++attempt) {
            session.poll_events();
            const auto extent = renderer.prepare(pixels());
            if (extent && renderer.present(triangle::background, draws)) {
                std::cout << "Presented " << extent->width << 'x' << extent->height << '\n';
                return *extent;
            }
        }
        throw std::runtime_error("No accepted frame");
    };
    auto last = frame({});
    auto near_draw = triangle::draw(mesh);
    near_draw.clip_from_local[14] = -0.25f;
    auto far_draw = triangle::draw(mesh);
    far_draw.clip_from_local[12] = 0.12f;
    far_draw.clip_from_local[14] = 0.25f;
    const vk::Draw near_first[] = {near_draw, far_draw};
    const vk::Draw far_first[] = {far_draw, near_draw};
    frame(near_first);
    frame(far_first);
    const vk::Draw draws[] = {triangle::draw(mesh)};
    for (int width : {640, 360, 720, 480}) {
        glfwSetWindowSize(handle, width, 360);
        const auto next = frame(draws);
        require(next.width != last.width, "Resize did not reach swapchain");
        last = next;
    }
    glfwIconifyWindow(handle);
    session.poll_events();
    const auto minimized = pixels();
    std::cout << "Iconified " << glfwGetWindowAttrib(handle, GLFW_ICONIFIED)
              << ", pixels " << minimized.width << 'x' << minimized.height << '\n';
    if (!minimized.width || !minimized.height)
        require(!renderer.prepare(minimized), "Acquisition allowed while minimized");
    glfwRestoreWindow(handle);
    frame(draws);
    glfwSetWindowShouldClose(handle, GLFW_TRUE);
    require(window.should_close(), "Close request");
}

int main(int argc, char** argv)
{
    try {
        demo::Validation validation(argc, argv);
        run(validation);
        return validation.failed ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "vulkan_checks: " << error.what() << '\n';
        return 1;
    }
}
