#include <archetra/render_gl/render.hpp>

#include <glad/gl.h>

#include <cassert>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace archetra::render_gl {
namespace {

bool initialized = false;

void require_initialized()
{
    if (!initialized)
        throw std::logic_error("RenderGL is not initialized");
}

void check_errors(const char* operation)
{
    std::string errors;
    for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError()) {
        if (error == GL_OUT_OF_MEMORY)
            throw std::runtime_error(std::string(operation) + ": GL_OUT_OF_MEMORY");
        errors += " " + std::to_string(error);
    }
    if (!errors.empty())
        throw std::runtime_error(std::string(operation) + ": OpenGL error(s)" + errors);
}

void validate_source(std::string_view source, const char* stage)
{
    if (source.empty() || !std::in_range<GLint>(source.size()))
        throw std::invalid_argument(std::string(stage) + ": invalid source length");
}

struct Shader {
    explicit Shader(GLenum type) : id(glCreateShader(type)) {}
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    ~Shader() { if (id) glDeleteShader(id); }

    GLuint id;

    void compile(std::string_view source, const char* stage) const
    {
        check_errors(stage);
        if (!id)
            throw std::runtime_error(std::string(stage) + ": glCreateShader returned zero");

        const auto length = static_cast<GLint>(source.size());
        const char* data = source.data();
        glShaderSource(id, 1, &data, &length);
        glCompileShader(id);
        GLint compiled = GL_FALSE;
        glGetShaderiv(id, GL_COMPILE_STATUS, &compiled);
        check_errors(stage);
        if (!compiled) {
            GLint size = 0;
            glGetShaderiv(id, GL_INFO_LOG_LENGTH, &size);
            std::string log(size, '\0');
            GLsizei written = 0;
            glGetShaderInfoLog(id, size, &written, log.data());
            check_errors(stage);
            log.resize(written);
            throw std::runtime_error(std::string(stage) + " compilation failed: " + log);
        }
    }
};

} // namespace

void initialize(GlProcLoader load)
{
    initialized = false;
    if (!load || !gladLoadGL(load))
        throw std::runtime_error("Cannot load OpenGL. Check the loader and current context.");
    if (!GLAD_GL_VERSION_3_3)
        throw std::runtime_error("OpenGL 3.3 or newer required");
    check_errors("OpenGL loading");
    GLint profile = 0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    check_errors("OpenGL profile query");
    if (!(profile & GL_CONTEXT_CORE_PROFILE_BIT))
        throw std::runtime_error("Desktop OpenGL core profile required");
    initialized = true;
}

Program Program::from_glsl(std::string_view vertex, std::string_view fragment)
{
    require_initialized();
    validate_source(vertex, "Vertex shader");
    validate_source(fragment, "Fragment shader");
    check_errors("Before program creation");
    Shader vs(GL_VERTEX_SHADER);
    vs.compile(vertex, "Vertex shader");
    Shader fs(GL_FRAGMENT_SHADER);
    fs.compile(fragment, "Fragment shader");

    Program program;
    program.id_ = glCreateProgram();
    check_errors("glCreateProgram");
    if (!program.id_)
        throw std::runtime_error("glCreateProgram returned zero");

    glAttachShader(program.id_, vs.id);
    glAttachShader(program.id_, fs.id);
    glLinkProgram(program.id_);
    GLint linked = GL_FALSE;
    glGetProgramiv(program.id_, GL_LINK_STATUS, &linked);
    check_errors("Program link");
    if (!linked) {
        GLint size = 0;
        glGetProgramiv(program.id_, GL_INFO_LOG_LENGTH, &size);
        std::string log(size, '\0');
        GLsizei written = 0;
        glGetProgramInfoLog(program.id_, size, &written, log.data());
        check_errors("Program link log");
        log.resize(written);
        throw std::runtime_error("Program link failed: " + log);
    }
    glDetachShader(program.id_, vs.id);
    glDetachShader(program.id_, fs.id);
    check_errors("Shader detach");
    return program;
}

Program::~Program()
{
    if (!id_)
        return;
    GLint current = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &current);
    if (static_cast<GLuint>(current) == id_)
        glUseProgram(0);
    glDeleteProgram(id_);
}

Program::Program(Program&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

Program& Program::operator=(Program&& other) noexcept
{
    if (this != &other) {
        Program previous(std::move(*this));
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

Mesh Mesh::from_vertices(std::span<const Vertex> triangles)
{
    require_initialized();
    if (triangles.empty() || triangles.size() % 3 != 0)
        throw std::invalid_argument("Mesh requires one or more complete triangles");
    if (!std::in_range<GLsizei>(triangles.size()))
        throw std::length_error("Vertex count exceeds OpenGL limits");

    check_errors("Before mesh creation");
    Mesh mesh;
    mesh.count_ = static_cast<GLsizei>(triangles.size());
    glGenVertexArrays(1, &mesh.vao_);
    glGenBuffers(1, &mesh.buffer_);
    check_errors("Allocate vertex array and buffer");
    if (!mesh.vao_ || !mesh.buffer_)
        throw std::runtime_error("OpenGL returned an empty vertex array or buffer name");

    glBindVertexArray(mesh.vao_);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.buffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(triangles.size_bytes()),
                 triangles.data(), GL_STATIC_DRAW);
    check_errors("Vertex upload");

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, r)));
    check_errors("Vertex layout");
    return mesh;
}

Mesh::~Mesh()
{
    if (vao_)
        glDeleteVertexArrays(1, &vao_);
    if (buffer_)
        glDeleteBuffers(1, &buffer_);
}

Mesh::Mesh(Mesh&& other) noexcept
    : vao_(std::exchange(other.vao_, 0)),
      buffer_(std::exchange(other.buffer_, 0)),
      count_(std::exchange(other.count_, 0)) {}

Mesh& Mesh::operator=(Mesh&& other) noexcept
{
    if (this != &other) {
        Mesh previous(std::move(*this));
        vao_ = std::exchange(other.vao_, 0);
        buffer_ = std::exchange(other.buffer_, 0);
        count_ = std::exchange(other.count_, 0);
    }
    return *this;
}

bool begin_frame(int width_pixels, int height_pixels, ClearColor clear)
{
    if (width_pixels < 0 || height_pixels < 0)
        throw std::invalid_argument("Negative framebuffer dimension");
    if (!width_pixels || !height_pixels)
        return false;

    require_initialized();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_pixels, height_pixels);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(clear.r, clear.g, clear.b, clear.a);
    glClear(GL_COLOR_BUFFER_BIT);
    return true;
}

void draw(const Program& program, const Mesh& mesh)
{
    require_initialized();
    assert(program.id_ && mesh.vao_);
    glUseProgram(program.id_);
    glBindVertexArray(mesh.vao_);
    glDrawArrays(GL_TRIANGLES, 0, mesh.count_);
}

} // namespace archetra::render_gl
