#include "assembly.hpp"
#include "hierarchy.hpp"

#include <archetra/math/math.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

namespace assembly {
namespace {

using namespace archetra::math;
using hierarchy::Entity;
using hierarchy::SpatialTransform;
using Parent = std::optional<Entity>;

constexpr double hz = 60;
constexpr float upper = 1.65f, forearm = 1.35f;

Mat4 box(Vec3 center, Vec3 size)
{
    return translation(center) * scaling(size);
}

Mat4 initial_load()
{
    return box({0, 0.47f, 0}, {0.34f, 0.35f, 0.34f});
}

} // namespace

Assembly::Assembly()
{
    const auto node = [&](Parent parent, Mat4 local) {
        const auto entity = world.create();
        world.emplace<SpatialTransform>(entity, local, parent);
        return entity;
    };
    const auto part = [&](Parent parent, Mat4 local) {
        const auto entity = node(parent, local);
        world.emplace<Renderable>(entity);
        return entity;
    };

    // Only the three joint frames carry children. Keep visual scales on leaves.
    part({}, box({0, -0.05f, 0}, {5, 0.08f, 4.5f}));
    base = part({}, {});
    shoulder = node({}, {});
    part(shoulder, scaling({0.57f, 0.57f, 0.57f}));
    part(shoulder, box({0, upper / 2, 0}, {0.32f, upper, 0.32f}));
    elbow = node(shoulder, {});
    part(elbow, scaling({0.51f, 0.51f, 0.51f}));
    part(elbow, box({0, forearm / 2, 0}, {0.23f, forearm, 0.23f}));
    palm = node(elbow, translation({0, forearm, 0}));
    part(palm, scaling({0.86f, 0.19f, 0.36f}));
    for (float x : {-0.29f, 0.29f})
        part(palm, box({x, 0.32f, 0}, {0.13f, 0.55f, 0.24f}));
    load = part(palm, initial_load());
    update_joints();
}

void Assembly::update_joints()
{
    const auto yaw = rotation_y(float(angles.yaw));
    world.try_get<SpatialTransform>(base)->local =
        yaw * box({0, 0.17f, 0}, {1.7f, 0.34f, 1.55f});
    world.try_get<SpatialTransform>(shoulder)->local =
        translation({0, 0.5f, 0}) * yaw * rotation_x(float(angles.shoulder));
    world.try_get<SpatialTransform>(elbow)->local =
        translation({0, upper, 0}) * rotation_x(float(angles.elbow));
}

void Assembly::step(Held held, Presses presses)
{
    if (presses.reset) {
        angles = {};
        update_joints();
        *world.try_get<SpatialTransform>(load) = {initial_load(), palm};
        return;
    }

    // One radian per second per axis. Bound yaw before converting to float.
    angles.yaw += (held.d - held.a) / hz;
    if (presses.quarter_turn)
        angles.yaw += std::numbers::pi / 2;
    angles.yaw = std::remainder(angles.yaw, 2 * std::numbers::pi);
    angles.shoulder = std::clamp(angles.shoulder + (held.w - held.s) / hz, -0.55, 1.1);
    angles.elbow = std::clamp(angles.elbow + (held.up - held.down) / hz, -1.4, 1.55);
    update_joints();

    // The current parent is the only attachment flag. Reparenting commits the parent and local transform together.
    if (presses.toggle_load) {
        const bool attached = world.try_get<SpatialTransform>(load)->parent.has_value();
        hierarchy::reparent(world, load, attached ? Parent{} : Parent{palm},
                            hierarchy::ReparentMode::keep_world);
    }
}

int Assembly::advance(double seconds, Held held, Presses presses)
{
    pending.reset |= presses.reset;
    pending.toggle_load |= presses.toggle_load;
    pending.quarter_turn |= presses.quarter_turn;

    fractional_steps += std::clamp(seconds, 0.0, 0.25) * hz;
    const int whole = static_cast<int>(fractional_steps);
    fractional_steps -= whole; // Discard excess whole ticks, retain sub-tick time.
    const int count = std::min(whole, 8);
    for (int i = 0; i < count; ++i)
        step(held, std::exchange(pending, {}));
    return count;
}

} // namespace assembly
