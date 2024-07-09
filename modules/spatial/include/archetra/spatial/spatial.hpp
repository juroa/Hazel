#pragma once

#include <archetra/math/math.hpp>

#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace archetra::spatial {

using NodeIndex = std::size_t;
inline constexpr NodeIndex no_parent = (std::numeric_limits<NodeIndex>::max)();

// Indices refer only to the current sequence. The application owns both fields.
struct Node {
    NodeIndex parent;
    math::Mat4 local;
};

enum class ReparentMode { keep_local, keep_world };

// Validate the entire forest and return a snapshot indexed like the input.
// Local matrices must be finite with final row (0, 0, 0, 1). Singular is valid.
[[nodiscard]] std::vector<math::Mat4> compute_world_transforms(std::span<const Node> nodes);

// Return a replacement for nodes[child]. The caller decides whether to apply it.
// Keep World checks the moved node after rounding. An unchanged parent only
// requires validation. Neither operation retains or modifies the input.
[[nodiscard]] Node reparented_node(std::span<const Node> nodes, NodeIndex child,
                                   NodeIndex new_parent, ReparentMode mode);

} // namespace archetra::spatial
