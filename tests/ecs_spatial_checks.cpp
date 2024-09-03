#include "hierarchy.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>

namespace {

using namespace hierarchy;
using enum ReparentMode;
namespace spatial = archetra::spatial;
namespace math = archetra::math;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

Mat4 offset(float x)
{
    return math::translation({x, 0, 0});
}

const Mat4& matrix(const WorldSnapshot& snapshot, Entity e)
{
    auto it = std::find(snapshot.entities.begin(), snapshot.entities.end(), e);
    require(it != snapshot.entities.end(), "missing output identity");
    return snapshot.transforms.at(it - snapshot.entities.begin());
}

// Verify stored components by handle when an operation fails.
template<class Error = std::invalid_argument>
void rejects(const World& world, auto operation)
{
    std::vector<std::pair<Entity, SpatialTransform>> before;
    world.each<SpatialTransform>([&](Entity e, const SpatialTransform& t) {
        before.emplace_back(e, t);
    });
    try {
        operation();
    } catch (const Error&) {
        for (const auto& [e, original] : before) {
            const auto* current = world.try_get<SpatialTransform>(e);
            require(current && current->parent == original.parent &&
                    std::memcmp(current->local.elements.data(), original.local.elements.data(),
                                16 * sizeof(float)) == 0, "failed operation changed component");
        }
        return;
    }
    throw std::runtime_error("expected operation to fail");
}

struct Marker {};

void assembly()
{
    World world;
    require(world_transforms(world).entities.empty(), "empty world");
    const auto bare = world.create();
    require(world_transforms(world).transforms.empty(), "nonspatial world");
    const auto base = world.create();
    world.emplace<SpatialTransform>(base, offset(10), std::nullopt);
    const auto first = world_transforms(world);
    require(first.entities.size() == 1 && matrix(first, base).elements == offset(10).elements,
            "single root");

    const auto arm = world.create();
    const auto tip = world.create();
    const auto other = world.create();
    world.emplace<SpatialTransform>(tip, offset(1), arm);
    world.emplace<SpatialTransform>(arm, offset(2), base);
    world.emplace<SpatialTransform>(other, offset(30), std::nullopt);
    auto expect_tip = [&](float x) {
        const auto snapshot = world_transforms(world);
        require(matrix(snapshot, tip).elements == offset(x).elements, "tip world");
    };
    const auto initial = world_transforms(world);
    expect_tip(13);
    // Migrate a row to another archetype. Compare values by identity in both orders.
    world.emplace<Marker>(base);
    expect_tip(13);
    world.try_get<SpatialTransform>(arm)->local = offset(4);
    expect_tip(15);
    reparent(world, arm, other, keep_local);
    expect_tip(35);
    reparent(world, arm, base, keep_world);
    expect_tip(35);
    require(world.try_get<SpatialTransform>(arm)->local.elements == offset(24).elements,
            "replacement local");
    reparent(world, arm, std::nullopt, keep_local);
    expect_tip(25);
    reparent(world, arm, base, keep_local);
    expect_tip(35);
    reparent(world, arm, std::nullopt, keep_world);
    expect_tip(35);
    reparent(world, arm, other, keep_world);
    expect_tip(35);

    rejects(world, [&] { reparent(world, bare, base, keep_local); });
    rejects(world, [&] { reparent(world, arm, bare, keep_world); });
    rejects(world, [&] { reparent(world, arm, arm, keep_local); });
    rejects(world, [&] { reparent(world, arm, tip, keep_world); });
    rejects(world, [&] { destroy_leaf(world, bare); });
    rejects<std::logic_error>(world, [&] { destroy_leaf(world, arm); });
    require(world.alive(bare), "nonparticipant deleted");
    destroy_leaf(world, tip);
    const auto after = world_transforms(world);
    require(!world.alive(tip) && after.entities.size() == 3 &&
            matrix(after, arm).elements == offset(34).elements, "leaf deletion");
    require(matrix(initial, tip).elements == offset(13).elements, "snapshot changed");
    destroy_leaf(world, arm);
    destroy_leaf(world, other);
}

void invalid_inputs()
{
    World world;
    const auto child = world.create();
    const auto parent = world.create();
    world.emplace<SpatialTransform>(child, offset(1), parent);
    auto invalid = [&] {
        rejects(world, [&] { (void)world_transforms(world); });
        rejects(world, [&] { reparent(world, child, std::nullopt, keep_local); });
    };
    invalid(); // Live parent without a spatial component.
    world.emplace<SpatialTransform>(parent, offset(2), child);
    invalid(); // Existing cycle.
    world.try_get<SpatialTransform>(parent)->parent.reset();
    world.destroy(parent); // Destroy parent directly to leave a dangling handle.
    invalid();
    const auto replacement = world.create();
    require(replacement.index == parent.index && replacement != parent, "expected slot reuse");
    world.emplace<SpatialTransform>(replacement, math::scaling({0, 1, 1}), std::nullopt);
    invalid(); // The old generation must not resolve to its replacement.
    world.try_get<SpatialTransform>(child)->parent.reset();
    rejects(world, [&] { reparent(world, parent, child, keep_local); });
    rejects(world, [&] { reparent(world, child, parent, keep_world); });
    rejects(world, [&] { destroy_leaf(world, parent); });

    auto preserve = [&] { reparent(world, child, replacement, keep_world); };
    rejects<std::domain_error>(world, preserve);
    reparent(world, child, replacement, keep_local);
    preserve(); // Unchanged singular parent requires no solve.
    reparent(world, child, std::nullopt, keep_local);
    world.try_get<SpatialTransform>(replacement)->local = offset(1e20f);
    rejects<std::domain_error>(world, preserve); // Rounded local loses the desired world x = 1.
    world.try_get<SpatialTransform>(replacement)->local(3, 0) = 1;
    rejects(world, preserve);
}

void differential(unsigned seed)
{
    // Logical array positions are fixed independently of ECS slot and query order.
    constexpr std::size_t count = 48;
    constexpr int rounds = 256;
    std::mt19937 random(seed);
    World world;
    std::vector<Entity> ids(count);
    std::vector<spatial::Node> nodes(count);
    std::vector<std::size_t> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), random);
    for (auto i : order)
        ids[i] = world.create();
    auto link = [&](std::size_t i) -> std::optional<Entity> {
        if (i == spatial::no_parent)
            return std::nullopt;
        return ids[i];
    };
    auto add = [&](std::size_t i) {
        auto parent = i < 4 ? spatial::no_parent : random() % std::min(i, count / 2);
        auto local = offset(float(int(random() % 41) - 20));
        local(1, 3) = float(i);
        nodes[i] = {parent, local};
        world.emplace<SpatialTransform>(ids[i], local, link(parent));
    };
    std::shuffle(order.begin(), order.end(), random);
    for (auto i : order)
        add(i);

    int comparisons = 0, stale = 0;
    auto compare = [&] {
        const auto expected = spatial::compute_world_transforms(nodes);
        const auto actual = world_transforms(world);
        require(actual.entities.size() == count && actual.transforms.size() == count, "output count");
        for (std::size_t i = 0; i < count; ++i) {
            const auto* t = world.try_get<SpatialTransform>(ids[i]);
            require(t && t->parent == link(nodes[i].parent) &&
                    t->local.elements == nodes[i].local.elements, "component mismatch");
            require(matrix(actual, ids[i]).elements == expected[i].elements, "world mismatch");
            ++comparisons;
        }
    };
    compare();
    for (int step = 0; step < rounds; ++step) {
        // Only the first half can be parents, so any second-half leaf is replaceable.
        const auto i = count / 2 + random() % (count / 2);
        const auto e = ids[i];
        switch (step % 4) {
        case 0: {
            const auto j = random() % count;
            nodes[j].local(0, 3) += 0.5f;
            world.try_get<SpatialTransform>(ids[j])->local = nodes[j].local;
            break;
        }
        case 1: {
            const auto parent = random() % 4 ? random() % (count / 2) : spatial::no_parent;
            const auto mode = random() % 2 ? keep_local : keep_world;
            nodes[i] = spatial::reparented_node(nodes, i, parent, mode);
            reparent(world, e, link(parent), mode);
            break;
        }
        case 2:
            if (!world.remove<Marker>(e))
                world.emplace<Marker>(e);
            break;
        case 3:
            destroy_leaf(world, e);
            ids[i] = world.create();
            require(ids[i].index == e.index && ids[i] != e, "slot generation");
            add(i);
            rejects(world, [&] { reparent(world, ids[0], e, keep_local); });
            ++stale;
            break;
        }
        compare();
    }
    std::cout << "seed " << seed << ", " << count << " entities, " << rounds
              << " mutations, " << comparisons << " exact world matches, "
              << stale << " stale destinations rejected\n";
}

} // namespace

int main()
{
    try {
        assembly();
        invalid_inputs();
        for (unsigned seed : {3u, 37u, 512u})
            differential(seed);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
