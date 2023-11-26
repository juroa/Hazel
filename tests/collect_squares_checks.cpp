#include "game.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace collect_squares;

namespace {

constexpr Input right{.right = true};
constexpr Input up{.up = true};
constexpr Input restart{.restart = true};
constexpr double tick = 1.0 / 60.0;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void movement()
{
    Game game;
    game.step(right);
    require(game.player.x == 8 && game.player.y == 0, "cardinal step");
    game.step({.left = true, .right = true, .up = true, .down = true});
    require(game.player.x == 8 && game.player.y == 0, "opposing inputs");

    game = {};
    game.step({.right = true, .up = true});
    require(game.player.x == game.player.y && game.player.x > 0 &&
            std::abs(std::hypot(game.player.x, game.player.y) - 8) < 0.00001f,
            "diagonal distance");
    for (int i = 0; i < 60; ++i)
        game.step({.right = true, .up = true});
    require(game.player.x == 296 && game.player.y == 176, "upper right containment");
    for (int i = 0; i < 120; ++i)
        game.step({.left = true, .down = true});
    require(game.player.x == -296 && game.player.y == -176, "lower left containment");
}

void collection()
{
    Game game;
    game.player = {42, 112};
    game.step({});
    require(game.score() == 0, "touching edges");
    game.step({.left = true});
    game.step({});
    require(game.score() == 1 && game.collected[1], "collect only once");
    game.step({.right = true, .restart = true});
    require(game.score() == 0 && game.player.x == 0 && game.player.y == 0,
            "active restart must skip movement");

    // Walk from the origin along both rows, without teleporting to any target.
    const auto walk = [&](Input input, int steps) {
        for (int i = 0; i < steps; ++i)
            game.step(input);
    };
    walk(up, 14);
    walk({.left = true}, 24);
    walk(right, 48);
    require(game.score() == 3 && !game.complete(), "upper row");
    walk({.down = true}, 28);
    walk({.left = true}, 48);
    require(game.score() == 6 && game.complete(), "all targets reachable");
    const auto finish = game.player;
    walk(right, 12);
    require(game.player.x == finish.x && game.player.y == finish.y, "completed game moved");
    game.step(restart);
    require(!game.complete() && game.score() == 0 && game.player.x == 0 && game.player.y == 0,
            "completed restart");
}

void timing()
{
    Simulation sim;
    sim.advance(3 * tick, right, {});
    sim.advance(tick / 4, right, restart);
    sim.advance(tick / 4, right, {});
    require(sim.game.player.x == 24, "restart before a step was due");
    sim.advance(2.5 * tick, {.right = true, .restart = true}, {});
    require(sim.game.player.x == 16, "expected one restart step followed by two moves");

    sim.advance(0, {}, up);
    sim.advance(2 * tick, {}, {});
    require(sim.game.player.y == 8, "a short tap must move once");

    sim = {};
    sim.advance(10.5 * tick, right, {});
    require(sim.game.player.x == 64, "eight-step limit");
    sim.advance(tick / 4, right, {});
    require(sim.game.player.x == 64, "excess whole steps must be dropped");
    sim.advance(tick / 4, right, {});
    require(sim.game.player.x == 72, "half-step remainder lost");

    sim = {};
    sim.advance(1.01, up, {}); // Clamping to 0.25 gives 15 whole steps and no fraction.
    sim.advance(tick / 2, up, {});
    require(sim.game.player.y == 64, "elapsed-time clamp");
}

} // namespace

int main()
{
    try {
        movement();
        collection();
        timing();
    } catch (const std::exception& error) {
        std::cerr << "collect_squares: " << error.what() << '\n';
        return 1;
    }
}
