#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace archetra::render_vk {

struct Surface;
struct Extent { std::uint32_t width, height; };
struct Vertex { float x, y, z, r, g, b; };
struct ClearColor { float r, g, b, a; };
struct Shaders { std::span<const std::uint32_t> vertex, fragment; };

class Renderer;

// Immutable triangle list. Keep the originating Renderer alive.
class Mesh {
public:
    Mesh(Renderer&, std::span<const Vertex> triangles);
    ~Mesh();
    Mesh(Mesh&&) noexcept;
    Mesh& operator=(Mesh&&) noexcept;

private:
    friend class Renderer;
    struct Data;
    std::unique_ptr<Data> data_;
};

struct Draw {
    const Mesh& mesh;
    std::array<float, 16> clip_from_local; // Column-major, Vulkan clip space.
};

// Single-threaded. Surface must outlive Renderer; SPIR-V spans are borrowed only during construction.
class Renderer {
public:
    Renderer(Surface, Shaders);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Supersedes any earlier preparation. No image is acquired here.
    [[nodiscard]] std::optional<Extent> prepare(Extent framebuffer);
    // Consumes one successful prepare(). Returns false when a swapchain frame is skipped.
    // Exits via std::_Exit if a failed fence wait leaves GPU completion uncertain.
    [[nodiscard]] bool present(ClearColor, std::span<const Draw>);

private:
    friend class Mesh;
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace archetra::render_vk
