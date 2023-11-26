#pragma once

#include <array>
#include <cstddef>

namespace collect_squares {

struct Point {
    float x, y;
};

constexpr float width = 640;
constexpr float height = 400;
constexpr float player_side = 48;
constexpr float target_side = 36;
constexpr std::array<Point, 6> targets{{
    {-192, 112}, {0, 112}, {192, 112},
    {-192, -112}, {0, -112}, {192, -112},
}};

struct Input {
    bool left{}, right{}, up{}, down{}, restart{};
};

struct Game {
    Point player{};
    std::array<bool, targets.size()> collected{};

    std::size_t score() const;
    bool complete() const { return score() == targets.size(); }
    void step(Input input);
};

// One display update can produce zero, one or several game steps.
struct Simulation {
    Game game;
    double fractional_steps{};
    Input pending{};

    void advance(double elapsed_seconds, Input held, Input presses);
};

} // namespace collect_squares
