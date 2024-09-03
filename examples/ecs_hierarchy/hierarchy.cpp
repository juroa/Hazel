#include "hierarchy.hpp"

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace hierarchy {
namespace {

namespace spatial = archetra::spatial;

struct EntityHash {
    std::size_t operator()(Entity e) const noexcept
    {
        return std::hash<std::uint64_t>{}((std::uint64_t{e.generation} << 32) | e.index);
    }
};

struct SpatialSnapshot {
    std::vector<Entity> entities;
    std::vector<spatial::Node> nodes;
    std::unordered_map<Entity, spatial::NodeIndex, EntityHash> indices;

    spatial::NodeIndex index_of(Entity entity) const
    {
        auto it = indices.find(entity);
        if (it == indices.end())
            throw std::invalid_argument("Entity missing from spatial snapshot");
        return it->second;
    }
};

SpatialSnapshot extract(const World& world)
{
    SpatialSnapshot result;
    std::vector<std::optional<Entity>> parents;
    world.each<SpatialTransform>([&](Entity e, const SpatialTransform& transform) {
        result.entities.push_back(e);
        result.nodes.push_back({spatial::no_parent, transform.local});
        parents.push_back(transform.parent);
    });

    // A child can appear before its parent in the query.
    result.indices.reserve(result.entities.size());
    for (std::size_t i = 0; i < result.entities.size(); ++i)
        result.indices.emplace(result.entities[i], i);
    for (std::size_t i = 0; i < parents.size(); ++i)
        if (parents[i])
            result.nodes[i].parent = result.index_of(*parents[i]);
    return result;
}

} // namespace

WorldSnapshot world_transforms(const World& world)
{
    auto snapshot = extract(world);
    return {std::move(snapshot.entities), spatial::compute_world_transforms(snapshot.nodes)};
}

void reparent(World& world, Entity child, std::optional<Entity> parent, ReparentMode mode)
{
    const auto snapshot = extract(world);
    const auto destination = parent ? snapshot.index_of(*parent) : spatial::no_parent;
    const auto proposal = spatial::reparented_node(snapshot.nodes, snapshot.index_of(child),
                                                    destination, mode);
    const SpatialTransform replacement{proposal.local, parent};

    // Membership was checked above. No structural change intervenes.
    static_assert(std::is_nothrow_copy_assignable_v<SpatialTransform>);
    *world.try_get<SpatialTransform>(child) = replacement;
}

void destroy_leaf(World& world, Entity entity)
{
    if (!world.has<SpatialTransform>(entity))
        throw std::invalid_argument("Expected a live spatial entity");
    world.each<SpatialTransform>([&](Entity, const SpatialTransform& transform) {
        if (transform.parent == entity)
            throw std::logic_error("Cannot delete a parent with children");
    });
    world.destroy(entity);
}

} // namespace hierarchy
