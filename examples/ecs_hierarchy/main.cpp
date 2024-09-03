#include "hierarchy.hpp"

#include <iostream>
#include <stdexcept>

using namespace hierarchy;
using archetra::math::translation;
using enum ReparentMode;

int main()
{
    World world;
    auto part = [&](float x, std::optional<Entity> parent = {}) {
        const auto e = world.create();
        world.emplace<SpatialTransform>(e, translation({x, 0, 0}), parent);
        return e;
    };
    const auto left = part(10);
    const auto right = part(30);
    const auto carriage = part(2, left);
    const auto probe = part(1, carriage);

    auto show = [&](const char* step) {
        const auto snapshot = world_transforms(world);
        std::cout << step << " | carriage local x = "
                  << world.try_get<SpatialTransform>(carriage)->local(0, 3);
        for (std::size_t i = 0; i < snapshot.entities.size(); ++i)
            if (snapshot.entities[i] == probe)
                std::cout << ", probe world x = " << snapshot.transforms[i](0, 3);
        std::cout << ", parts = " << snapshot.entities.size() << '\n';
    };
    show("On left rail");
    world.try_get<SpatialTransform>(carriage)->local = translation({4, 0, 0});
    show("Slide carriage");
    reparent(world, carriage, right, keep_local);
    show("Right rail, keep local");
    reparent(world, carriage, left, keep_world);
    show("Left rail, keep world");
    reparent(world, carriage, std::nullopt, keep_world);
    show("Detached, keep world");

    try {
        reparent(world, carriage, probe, keep_local);
        return 1;
    } catch (const std::invalid_argument& e) {
        std::cout << "Rejected cycle | " << e.what() << '\n';
    }
    try {
        destroy_leaf(world, carriage);
        return 1;
    } catch (const std::logic_error& e) {
        std::cout << "Rejected deletion | " << e.what() << '\n';
    }
    destroy_leaf(world, probe);
    show("Probe removed");
}
