#include "ecs_shared.hpp"

void insert_shared(archetra::ecs::World& world, archetra::ecs::Entity entity)
{
    world.emplace<SharedValue>(entity, 42);
}
