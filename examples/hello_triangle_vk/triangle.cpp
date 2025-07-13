#include "triangle.hpp"

#include <cstdint>

namespace triangle {

vk::Shaders shaders()
{
    static constexpr std::uint32_t vertex[] = {
#include "triangle.vert.inc"
    };
    static constexpr std::uint32_t fragment[] = {
#include "triangle.frag.inc"
    };
    return {vertex, fragment};
}

} // namespace triangle
