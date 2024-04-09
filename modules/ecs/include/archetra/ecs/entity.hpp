#pragma once

#include <cstdint>

namespace archetra::ecs {

// Local to one World. Generation zero is never live.
struct Entity {
    std::uint32_t index{};
    std::uint32_t generation{};

    bool operator==(const Entity&) const = default;
};

} // namespace archetra::ecs
