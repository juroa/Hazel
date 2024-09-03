#pragma once

#include <archetra/ecs/world.hpp>

namespace assembly {

struct Renderable {}; // Every marked entity uses the same cube.

struct Held {
    bool a{}, d{}, w{}, s{}, up{}, down{};
};

struct Presses {
    bool reset{}, toggle_load{}, quarter_turn{};
};

struct Angles {
    double yaw = -0.85, shoulder = 0.55, elbow = 1.0; // Radians.
};

struct Assembly {
    archetra::ecs::World world;
    archetra::ecs::Entity base, shoulder, elbow, palm, load;
    Angles angles;

    Assembly();
    // Supply finite elapsed seconds for a drawable frame. Returns ticks executed.
    int advance(double seconds, Held held, Presses presses);

private:
    double fractional_steps{};
    Presses pending{};
    void step(Held held, Presses presses);
    void update_joints();
};

} // namespace assembly
