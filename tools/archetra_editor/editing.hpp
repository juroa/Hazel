#pragma once

#include <archetra/scene/scene.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace editor {

using namespace archetra;
using scene::ObjectId;
using Parent = std::optional<ObjectId>;

struct Row {
    std::size_t index;
    int depth;
};

std::vector<Row> hierarchy(const scene::Document&);
std::string utf8(const std::filesystem::path&);
int pixel_edge(float edge, float logical_size, int pixels);

struct Transform {
    using Fields = std::array<std::string, 3>;
    Fields position;
    Fields degrees{"0", "0", "0"};
    Fields factors{"1", "1", "1"};
    bool reset_basis{};
};

math::Mat4 edited_local(const math::Mat4&, const Transform&);

enum class Edit { none, root, child, rename, mesh, transform, parent, erase, open, save, save_as, close };

struct Draft {
    Edit edit{};
    std::string text;
    Parent parent;
    bool keep_world{};
    bool cube{};
    bool confirm{};
    Transform transform;
};

struct Editor {
    scene::Document document;
    std::filesystem::path path;
    Parent selection;
    bool dirty{}, done{};
    Draft draft;
    std::string error;
    int generation{};
    bool reset_sidebar{}, reset_parents{};

    void begin(Edit);
    void cancel();
    // False keeps the draft open for confirmation or correction.
    bool apply();

private:
    bool apply_file(bool confirmed);
    bool apply_object();
};

} // namespace editor
