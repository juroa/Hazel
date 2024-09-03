#pragma once

#include <archetra/ecs/world.hpp>
#include <archetra/spatial/spatial.hpp>

#include <optional>
#include <vector>

namespace hierarchy {

using archetra::ecs::Entity;
using archetra::ecs::World;
using archetra::math::Mat4;
using archetra::spatial::ReparentMode;

struct SpatialTransform {
    Mat4 local;
    std::optional<Entity> parent;
};

// Owning historical values. Entity i may no longer be alive when read later.
struct WorldSnapshot {
    std::vector<Entity> entities;
    std::vector<Mat4> transforms;
};

// All handles, including stored parents, must come from this same World.
// Call outside queries, without intervening mutations.
[[nodiscard]] WorldSnapshot world_transforms(const World& world);
void reparent(World& world, Entity child, std::optional<Entity> parent, ReparentMode mode);
void destroy_leaf(World& world, Entity entity);

} // namespace hierarchy
