#include <archetra/render_gl/render.hpp>

#include <iostream>
#include <stdexcept>

namespace gl = archetra::render_gl;

int main()
{
    // No GL procedure is available. Either zero extent must skip all GL work.
    if (gl::begin_frame(0, 480, {}) || gl::begin_frame(640, 0, {}) ||
        gl::begin_frame(0, 480, {}, gl::DepthTest::less) ||
        gl::begin_frame(640, 0, {}, gl::DepthTest::less)) {
        std::cerr << "A zero-sized frame was accepted\n";
        return 1;
    }

    try {
        gl::initialize(nullptr);
    } catch (const std::runtime_error& error) {
        std::cout << error.what() << '\n';
        return 0;
    }
    std::cerr << "A null loader was accepted\n";
    return 1;
}
