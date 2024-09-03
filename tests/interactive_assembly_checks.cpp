#include "assembly.hpp"
#include "hierarchy.hpp"

#include <archetra/math/math.hpp>

#include <cmath>
#include <cstddef>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {

using namespace assembly;
using namespace archetra::math;
using namespace hierarchy;

constexpr double tick = 1.0 / 60;
constexpr Held positive{.d = true, .w = true, .up = true};
constexpr Presses toggle{.toggle_load = true};
constexpr Presses jump{.quarter_turn = true};

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

Mat4 pose(const WorldSnapshot& snapshot, Entity entity)
{
    for (std::size_t i = 0; i < snapshot.entities.size(); ++i)
        if (snapshot.entities[i] == entity)
            return snapshot.transforms[i];
    throw std::runtime_error("Missing participant");
}

Vec3 center(const Mat4& m)
{
    return {m(0, 3), m(1, 3), m(2, 3)};
}

// A few float compositions over the roughly four-unit reach of this arm.
constexpr float tolerance = 0.00001f;

bool near(const Mat4& a, const Mat4& b)
{
    for (std::size_t i = 0; i < 16; ++i)
        if (!(std::abs(a.elements[i] - b.elements[i]) <= tolerance))
            return false;
    return true;
}

void articulation()
{
    Assembly arm;
    const auto initial = world_transforms(arm.world);
    int visible = 0;
    for (auto e : initial.entities) {
        const bool joint = e == arm.shoulder || e == arm.elbow || e == arm.palm;
        const bool drawn = arm.world.has<Renderable>(e);
        require(drawn != joint, "Joint visibility");
        visible += drawn;
    }
    require(initial.entities.size() == 13 && visible == 10, "Assembly membership");
    const auto parent = [&](Entity e) { return arm.world.try_get<SpatialTransform>(e)->parent; };
    require(!parent(arm.base) && !parent(arm.shoulder) && parent(arm.elbow) == arm.shoulder &&
            parent(arm.palm) == arm.elbow && parent(arm.load) == arm.palm, "Joint chain");

    // Check joint positions and rigid segment lengths against forward kinematics.
    const auto check = [&](const WorldSnapshot& snapshot, Vec3 hinge, Vec3 tip) {
        const auto a = center(pose(snapshot, arm.shoulder));
        const auto b = center(pose(snapshot, arm.elbow));
        const auto c = center(pose(snapshot, arm.palm));
        require(length(a - Vec3{0, 0.5f, 0}) < tolerance &&
                length(b - hinge) < tolerance && length(c - tip) < tolerance, "Joint positions");
        require(std::abs(length(b - a) - 1.65f) < tolerance &&
                std::abs(length(c - b) - 1.35f) < tolerance, "Rigid segments");
    };
    check(initial, {-0.647930f, 1.906665f, 0.569192f}, {-1.661939f, 1.934738f, 1.459976f});
    arm.advance(tick, {true, true, true, true, true, true}, {});
    require(near(pose(initial, arm.palm), pose(world_transforms(arm.world), arm.palm)),
            "Opposing keys");
    for (int i = 0; i < 15; ++i)
        arm.advance(tick, positive, {});
    const auto moved = world_transforms(arm.world);
    check(moved, {-0.668332f, 1.649566f, 0.976898f}, {-1.344739f, 1.027118f, 1.965600f});
    require(!near(pose(initial, arm.base), pose(moved, arm.base)), "Base rotation");
    for (int i = 0; i < 15; ++i)
        arm.advance(tick, {.a = true, .s = true, .down = true}, {});
    require(near(pose(initial, arm.load), pose(world_transforms(arm.world), arm.load)),
            "Reverse motion propagates to load");
}

void attachment()
{
    Assembly arm;
    const auto load = [&] { return pose(world_transforms(arm.world), arm.load); };
    const auto local = [&] { return *arm.world.try_get<SpatialTransform>(arm.load); };
    const auto original = load();
    arm.advance(tick, {}, toggle);
    require(!local().parent && near(load(), original), "Keep World detach");
    arm.advance(6 * tick, positive, jump);
    require(near(load(), original), "Independent load");

    // A singular destination must leave the detached load and its link intact.
    auto& palm = *arm.world.try_get<SpatialTransform>(arm.palm);
    const auto saved = palm.local;
    palm.local = scaling({0, 1, 1});
    try {
        arm.advance(tick, {}, toggle);
        throw std::runtime_error("Accepted singular destination");
    } catch (const std::domain_error&) {
        require(!local().parent && near(load(), original), "Failed edit changed load");
    }
    palm.local = saved;
    arm.advance(tick, {}, toggle);
    require(local().parent == arm.palm && near(load(), original), "Reattachment snapped");
    const auto offset = local().local;
    arm.advance(tick, {}, jump);
    const auto p = center(original);
    require(near(local().local, offset) &&
            length(center(load()) - Vec3{p.z, p.y, -p.x}) < tolerance, "Inherited quarter turn");
}

void timing()
{
    Assembly arm;
    const auto initial = world_transforms(arm.world);
    const auto attached = [&] { return arm.world.try_get<SpatialTransform>(arm.load)->parent == arm.palm; };
    require(arm.advance(0.5 * tick, positive, toggle) == 0 && attached(), "Premature step");
    require(arm.advance(0, {}, jump) == 0, "Zero elapsed");
    require(arm.advance(4 * tick, {.d = true}, jump) == 4 && !attached(), "Pending toggle");
    const double yaw = -0.85 + 4 * tick + std::numbers::pi / 2;
    require(std::abs(arm.angles.yaw - yaw) < 1e-12, "Held input and single turn");
    const auto start = center(pose(initial, arm.load));
    const auto released = center(pose(world_transforms(arm.world), arm.load));
    // Detachment follows the first tick's turn. Later ticks only move the arm.
    const double turn = std::numbers::pi / 2 + tick;
    require(std::abs(released.x - (start.x * std::cos(turn) + start.z * std::sin(turn))) < tolerance &&
            std::abs(released.z - (start.z * std::cos(turn) - start.x * std::sin(turn))) < tolerance,
            "Attachment order during catch-up");

    arm.advance(0, {}, toggle);
    arm.advance(0, {}, jump);
    require(arm.advance(0.5 * tick, positive, {true, true, true}) == 1 && attached(), "Reset priority");
    const auto reset = world_transforms(arm.world);
    for (auto e : initial.entities)
        require(near(pose(reset, e), pose(initial, e)), "Reset pose");
    arm.advance(tick, {}, {});
    require(attached() && arm.angles.yaw == -0.85, "Stale actions after reset");

    require(arm.advance(0.5 * tick, {}, {}) == 0, "Half step");
    require(arm.advance(1.01, {.d = true}, toggle) == 8 && !attached(), "Catch-up cap");
    require(std::abs(arm.angles.yaw - (-0.85 + 8 * tick)) < 1e-12, "Eight held steps");
    require(arm.advance(0.25 * tick, {}, {}) == 0 && arm.advance(0.25 * tick, {}, {}) == 1,
            "Clamp, discard whole backlog and preserve fraction");
    require(arm.advance(3 * tick, positive, {.reset = true}) == 3 && attached() &&
            std::abs(arm.angles.yaw - (-0.85 + 2 * tick)) < 1e-12, "Held steps after reset");

    Assembly fast;
    int steps = 0;
    for (int i = 0; i < 576; ++i)
        steps += fast.advance(1.0 / 144, {}, {});
    require(steps == 239 || steps == 240, "Fractional cadence");
    require(steps + fast.advance(1.0 / 144, {}, {}) == 240, "Continued advancement");
}

} // namespace

int main()
{
    try {
        articulation();
        attachment();
        timing();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
