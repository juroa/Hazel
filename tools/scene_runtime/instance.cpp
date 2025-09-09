#include "instance.hpp"
#include "hierarchy.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>

namespace scene_runtime {
namespace {
using namespace archetra;
struct Cube { scene::ObjectId id; };
struct Root { float initial_y; };
} // namespace

Instance::Instance(const scene::Document& document)
{
    std::map<scene::ObjectId, ecs::Entity> entities;
    for (const auto& object : document.objects()) {
        if (object.mesh && *object.mesh != "cube")
            throw std::invalid_argument("Unsupported mesh " + *object.mesh +
                                        " on ID " + std::to_string(object.id.value));
        entities.emplace(object.id, world_.create());
    }
    // All parent handles exist now, including forward references.
    for (const auto& object : document.objects()) {
        const auto entity = entities.at(object.id);
        std::optional<ecs::Entity> parent;
        if (object.parent)
            parent = entities.at(*object.parent);
        else
            world_.emplace<Root>(entity, object.local(1, 3));
        world_.emplace<hierarchy::SpatialTransform>(entity, object.local, parent);
        if (object.mesh)
            world_.emplace<Cube>(entity, object.id);
    }
    extract();
}

void Instance::extract()
{
    const auto snapshot = hierarchy::world_transforms(world_);
    poses_.clear();
    for (std::size_t i = 0; i < snapshot.entities.size(); ++i)
        if (const auto* cube = world_.try_get<Cube>(snapshot.entities[i]))
            poses_.push_back({cube->id, snapshot.transforms[i]});
    std::ranges::sort(poses_, {}, &CubePose::id);
}

void Instance::advance(double seconds)
{
    if (!std::isfinite(seconds))
        throw std::invalid_argument("Expected finite elapsed seconds");
    fraction_ += std::clamp(seconds, 0.0, 0.25) * 60;
    const int whole = int(fraction_);
    fraction_ -= whole;
    if (!whole)
        return;

    // The motion is a closed function of the tick. Evaluate only the last visible pose.
    phase_ = (phase_ + std::min(whole, 8)) % 240;
    const double offset = 0.5 * std::sin(2 * std::numbers::pi * phase_ / 240);
    world_.each<Root, hierarchy::SpatialTransform>(
        [&](ecs::Entity, const Root& root, hierarchy::SpatialTransform& transform) {
            transform.local(1, 3) = phase_ % 120 == 0 ? root.initial_y : float(root.initial_y + offset);
        });
    extract();
}

} // namespace scene_runtime
