#pragma once

#include <archetra/ecs/entity.hpp>
#include <archetra/ecs/world.hpp>

struct SharedValue { int number; };

void insert_shared(archetra::ecs::World& world, archetra::ecs::Entity entity);
