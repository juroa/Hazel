#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace collect_squares {
namespace {

constexpr double steps_per_second = 60;
constexpr float speed = 480; // Logical units per second.

Input combine(Input a, Input b)
{
    return {a.left || b.left, a.right || b.right, a.up || b.up,
            a.down || b.down, a.restart || b.restart};
}

} // namespace

std::size_t Game::score() const
{
    return static_cast<std::size_t>(std::count(collected.begin(), collected.end(), true));
}

void Game::step(Input input)
{
    if (input.restart) {
        *this = Game{};
        return;
    }
    if (complete())
        return;

    const int dx = input.right - input.left;
    const int dy = input.up - input.down;
    float distance = float(speed / steps_per_second);
    if (dx && dy)
        distance /= std::numbers::sqrt2_v<float>;

    constexpr float limit_x = (width - player_side) / 2;
    constexpr float limit_y = (height - player_side) / 2;
    player.x = std::clamp(player.x + float(dx) * distance, -limit_x, limit_x);
    player.y = std::clamp(player.y + float(dy) * distance, -limit_y, limit_y);

    // Positive area on both axes. Merely touching an edge does not count.
    constexpr float reach = (player_side + target_side) / 2;
    for (std::size_t i = 0; i < targets.size(); ++i) {
        if (std::abs(player.x - targets[i].x) < reach &&
            std::abs(player.y - targets[i].y) < reach)
            collected[i] = true;
    }
}

void Simulation::advance(double elapsed_seconds, Input held, Input presses)
{
    held.restart = false; // Only a press can restart the game.
    pending = combine(pending, presses);
    // Count time in steps. Keep the fraction even when we drop excess whole steps.
    fractional_steps += std::clamp(elapsed_seconds, 0.0, 0.25) * steps_per_second;
    const int whole = static_cast<int>(fractional_steps);
    fractional_steps -= whole;
    for (int i = 0; i < std::min(whole, 8); ++i)
        game.step(combine(held, std::exchange(pending, Input{})));
}

} // namespace collect_squares
