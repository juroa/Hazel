#pragma once

#include "workspace.hpp"
#include "../gl_cube.hpp"

namespace editor {

struct Viewport {
    Viewport();
    void begin(Pixels area, bool dark) const;
    void draw(const archetra::math::Mat4& matrix, bool highlight) const;
    void guides(const archetra::math::Mat4& clip) const;
    void finish(int width, int height) const;

private:
    archetra::render_gl::Mesh cube, planes;
    archetra::render_gl::Program normal, selected, grid;
};

} // namespace editor
