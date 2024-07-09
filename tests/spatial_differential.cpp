#include "spatial_reference.hpp"

#include <iomanip>
#include <iostream>
#include <random>

namespace {

using namespace spatial_tests;
namespace math = archetra::math;
constexpr std::size_t count = 128;
constexpr int forests = 32;

// Walk ancestors directly from node i up to its root.
auto reference(std::span<const Node> nodes, NodeIndex i, bool round_level)
{
    std::vector<NodeIndex> path;
    while (nodes[i].parent != no_parent) {
        require(path.size() < nodes.size(), "reference found a cycle");
        path.push_back(i);
        i = nodes[i].parent;
    }
    auto result = coefficients(nodes[i].local);
    for (auto it = path.rbegin(); it != path.rend(); ++it)
        result = product(result, nodes[*it].local, round_level);
    return result;
}

// With one edge changed in a forest, a new cycle must include the changed node.
bool reaches_root(std::span<const Node> nodes, NodeIndex i)
{
    for (std::size_t step = 0; step < nodes.size(); ++step) {
        if (i >= nodes.size())
            return false;
        i = nodes[i].parent;
        if (i == no_parent)
            return true;
    }
    return false;
}

Mat4 random_local(std::mt19937& random)
{
    const auto unit = [&] { return float(int(random() % 1025) - 512) / 512; };
    auto local = math::translation({2 * unit(), 2 * unit(), 2 * unit()});
    local(0, 1) = unit() / 8;
    local(2, 0) = unit() / 8;
    const float sign = random() % 2 ? 1.f : -1.f;
    const auto scale = math::scaling({sign * (1 + unit() / 8), 1 + unit() / 8, 1 + unit() / 8});
    const auto x = math::rotation_x(unit());
    const auto y = math::rotation_y(unit());
    return local * x * y * scale;
}


void run(unsigned seed)
{
    std::mt19937 random(seed);
    double storage_error = 0, double_error = 0, budget = 0;
    int accepted = 0, rejected = 0;
    for (int f = 0; f < forests; ++f) {
        std::array<NodeIndex, count> index{};
        for (NodeIndex i = 0; i < count; ++i) {
            index[i] = i;
            std::swap(index[i], index[random() % (i + 1)]);
        }
        std::vector<Node> nodes(count);
        for (NodeIndex i = 0; i < count; ++i) {
            NodeIndex parent = no_parent;
            if (i == 3 || i == 4)
                parent = index[0];
            else if (i == 5)
                parent = index[3];
            else if (i > 5)
                parent = index[random() % i];
            nodes[index[i]] = {parent, random_local(random)};
        }

        const auto before = nodes;
        const auto worlds = compute_world_transforms(nodes);
        require(worlds.size() == count, "world count");
        for (NodeIndex i = 0; i < count; ++i) {
            const auto stored = reference(nodes, i, true);
            const auto unrounded = reference(nodes, i, false);
            const auto actual = coefficients(worlds[i]);
            for (std::size_t k = 0; k < 16; ++k) {
                require(std::isfinite(actual[k]), "non-finite world");
                storage_error = std::max(storage_error, std::abs(actual[k] - stored[k]));
                double_error = std::max(double_error, std::abs(actual[k] - unrounded[k]));
            }
        }
        require(storage_error == 0, "difference from per-level float reference");

        const auto change = [&](NodeIndex child, NodeIndex parent) {
            auto proposed = nodes;
            proposed[child].parent = parent;
            const bool valid = reaches_root(proposed, child);
            for (auto mode : {ReparentMode::keep_local, ReparentMode::keep_world}) {
                Node replacement{};
                try {
                    replacement = reparented_node(nodes, child, parent, mode);
                } catch (const std::invalid_argument&) {
                    require(!valid, "valid change rejected");
                    ++rejected;
                    continue;
                }
                require(valid && replacement.parent == parent, "wrong proposed topology");
                proposed[child] = replacement;
                for (NodeIndex i = 0; i < count; ++i)
                    require(reaches_root(proposed, i), "new forest is cyclic");
                if (mode == ReparentMode::keep_local) {
                    require(replacement.local.elements == nodes[child].local.elements, "local changed");
                } else {
                    budget = std::max(budget, check_world(reference(proposed, child, true),
                                                          reference(nodes, child, true)));
                }
                ++accepted;
            }
        };

        change(index[0], index[0]);
        change(index[0], index[5]);
        change(index[5], no_parent);
        change(index[1], index[4]);
        // A smaller creation index cannot be a descendant.
        for (int attempt = 0; attempt < 6; ++attempt) {
            const auto child = 6 + random() % (count - 6);
            auto parent = random() % child;
            if (nodes[index[child]].parent == index[parent])
                parent = (parent + 1) % child;
            change(index[child], index[parent]);
        }
        unchanged(nodes, before);
    }
    require(accepted == 16 * forests && rejected == 4 * forests, "reparent counts");
    std::cout << std::setprecision(10) << "seed " << seed << ", " << forests << " forests of "
              << count << ", reparent accepted/rejected " << accepted << '/' << rejected
              << ", max abs vs per-level float " << storage_error
              << ", max abs vs double chain " << double_error
              << ", max Keep World tolerance fraction " << budget << '\n';
}

} // namespace

int main()
{
    try {
        for (unsigned seed : {11u, 99u, 4096u})
            run(seed);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
