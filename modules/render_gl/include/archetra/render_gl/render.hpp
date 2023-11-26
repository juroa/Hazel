#pragma once

#include <span>
#include <string_view>

namespace archetra::render_gl {

using GlProc = void (*)();
using GlProcLoader = GlProc (*)(const char*);

// Load OpenGL 3.3+ core entry points for the current context on this thread.
void initialize(GlProcLoader load);

// Attribute 0: vec2 position. Attribute 1: vec3 color.
struct Vertex {
    float x, y;
    float r, g, b;
};

// Attribute 0: vec3 position. Attribute 1: vec3 color.
struct Vertex3D {
    float x, y, z;
    float r, g, b;
};

struct ClearColor {
    float r, g, b, a;
};

class Mesh;

// Factory inputs are borrowed only for the duration of the call.
// Moved-from objects can be destroyed or assigned to, but cannot be drawn.
class Program {
public:
    static Program from_glsl(std::string_view vertex, std::string_view fragment);
    // Binds this program and copies the matrix into its active mat4 uniform.
    // The name and the column-major values are borrowed only during the call.
    void set_mat4(const char* name, std::span<const float, 16> values) const;
    ~Program();
    Program(Program&& other) noexcept;
    Program& operator=(Program&& other) noexcept;

private:
    Program() = default;
    unsigned int id_ = 0;
    friend void draw(const Program&, const Mesh&);
};

class Mesh {
public:
    // Leaves this mesh's VAO and array buffer bound.
    static Mesh from_vertices(std::span<const Vertex> triangles);
    static Mesh from_vertices_3d(std::span<const Vertex3D> triangles);
    ~Mesh();
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

private:
    Mesh() = default;
    template<class V>
    static Mesh upload(std::span<const V> triangles, int position_components);
    unsigned int vao_ = 0;
    unsigned int buffer_ = 0;
    int count_ = 0;
    friend void draw(const Program&, const Mesh&);
};

enum class DepthTest { disabled, less };

// The less mode requires a depth buffer, enables writes and clears depth to 1.
// A zero extent returns false without issuing GL commands. Skip draw and
// presentation until the next successful begin_frame.
[[nodiscard]] bool begin_frame(int width_pixels, int height_pixels, ClearColor clear,
                               DepthTest depth = DepthTest::disabled);
// Leaves the program and VAO bound. Does not change GL_ARRAY_BUFFER.
void draw(const Program& program, const Mesh& mesh);

} // namespace archetra::render_gl
