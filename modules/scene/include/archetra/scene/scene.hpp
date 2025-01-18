#pragma once

#include <archetra/math/math.hpp>
#include <archetra/spatial/spatial.hpp>

#include <cstdint>
#include <compare>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace archetra::scene {

struct ObjectId {
    std::uint64_t value{};
    auto operator<=>(const ObjectId&) const = default;
};

struct Object {
    ObjectId id;
    std::string name;
    std::optional<ObjectId> parent;
    math::Mat4 local;
    std::optional<std::string> mesh;
};

class Document {
public:
    Document() = default;
    Document(Document&&) noexcept = default;
    Document& operator=(Document&&) noexcept = default;

    // Ascending document-local IDs. Reacquire all borrows after edits or moves.
    [[nodiscard]] std::span<const Object> objects() const noexcept;
    [[nodiscard]] const Object* find(ObjectId id) const noexcept;
    // Owning snapshot aligned with objects() at this call.
    [[nodiscard]] std::vector<math::Mat4> world_transforms() const;

    [[nodiscard]] ObjectId create(std::string name, math::Mat4 local,
                                  std::optional<ObjectId> parent = {},
                                  std::optional<std::string> mesh = {});
    void rename(ObjectId id, std::string name);
    void set_mesh(ObjectId id, std::optional<std::string> mesh);
    void set_local(ObjectId id, math::Mat4 local);
    void reparent(ObjectId id, std::optional<ObjectId> parent,
                  spatial::ReparentMode mode);
    void erase_leaf(ObjectId id);

    // UTF-8 v1 scene files.
    [[nodiscard]] static Document load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;

private:
    std::vector<Object> objects_;
    std::uint64_t last_id_{};
};

} // namespace archetra::scene
