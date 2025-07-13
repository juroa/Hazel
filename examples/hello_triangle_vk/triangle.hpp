#pragma once

#include <archetra/render_vk/render.hpp>

namespace triangle {

namespace vk = archetra::render_vk;

vk::Shaders shaders();

// Already in Vulkan clip space. The top vertex has negative Y.
inline constexpr vk::Vertex vertices[] = {
    { 0.00f, -0.78f, 0.5f, 1.00f, 0.86f, 0.24f},
    {-0.76f,  0.67f, 0.5f, 1.00f, 0.22f, 0.19f},
    { 0.76f,  0.67f, 0.5f, 0.08f, 0.84f, 0.94f},
};
inline constexpr vk::ClearColor background{0.035f, 0.055f, 0.11f, 1};

inline vk::Draw draw(const vk::Mesh& mesh)
{
    return {mesh, {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
}

} // namespace triangle
