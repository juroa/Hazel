#include <archetra/ecs/world.hpp>

#include <iostream>
#include <vector>

using archetra::ecs::Entity;
using archetra::ecs::World;

struct Position { float x, y; };
struct Velocity { float x, y; };
struct Lifetime { float seconds; };

void move_particles(World& world, float dt)
{
    world.each<Position, const Velocity>([dt](Entity, Position& p, const Velocity& v) {
        p.x += v.x * dt;
        p.y += v.y * dt;
    });
}

void expire_particles(World& world, float dt)
{
    std::vector<Entity> expired;
    world.each<Lifetime>([&](Entity entity, Lifetime& life) {
        life.seconds -= dt;
        if (life.seconds <= 0)
            expired.push_back(entity);
    });
    for (Entity entity : expired)
        world.destroy(entity);
}

void report(const World& world, int tick)
{
    std::cout << "Tick " << tick << '\n';
    world.each<Position>([&](Entity entity, const Position& p) {
        std::cout << "  " << entity.index << " at (" << p.x << ", " << p.y << ")"
                  << (world.has<Velocity>(entity) ? " moving" : " resting") << '\n';
    });
}

int main()
{
    World world;
    const auto spark = world.create();
    world.emplace<Position>(spark, 0.f, 0.f);
    world.emplace<Velocity>(spark, 2.f, 4.f);
    world.emplace<Lifetime>(spark, 1.5f);

    const auto ember = world.create();
    world.emplace<Position>(ember, 3.f, 2.f);
    world.emplace<Velocity>(ember, 0.f, -2.f);

    report(world, 0);
    for (int tick = 1; tick <= 4; ++tick) {
        move_particles(world, 0.5f);
        expire_particles(world, 0.5f);
        if (tick == 2)
            world.remove<Velocity>(ember);
        report(world, tick);
    }
}
