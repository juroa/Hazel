#include <archetra/spatial/spatial.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace archetra::spatial {
namespace {

using math::Mat4;
constexpr double tolerance = 64.0 * std::numeric_limits<float>::epsilon();

void validate_affine(const Mat4& m)
{
    for (float value : m.elements) {
        if (!std::isfinite(value))
            throw std::invalid_argument("Non-finite local transform");
    }
    if (m(3, 0) != 0 || m(3, 1) != 0 || m(3, 2) != 0 || m(3, 3) != 1)
        throw std::invalid_argument("Local transform must be affine");
}

float checked_float(double value)
{
    if (!std::isfinite(value) || std::abs(value) > (std::numeric_limits<float>::max)())
        throw std::overflow_error("Transform coefficient outside finite float range");
    return static_cast<float>(value);
}

Mat4 compose(const Mat4& parent, const Mat4& local)
{
    Mat4 result{};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 4; ++j) {
            double sum = 0;
            for (std::size_t k = 0; k < 3; ++k)
                sum += double(parent(i, k)) * local(k, j);
            if (j == 3)
                sum += parent(i, 3);
            result(i, j) = checked_float(sum);
        }
    }
    result(3, 3) = 1;
    return result;
}

std::vector<NodeIndex> parent_first(std::span<const Node> nodes)
{
    for (const auto& node : nodes) {
        if (node.parent != no_parent && node.parent >= nodes.size())
            throw std::invalid_argument("Parent index outside forest");
        validate_affine(node.local);
    }

    enum class State : unsigned char { unseen, visiting, done };
    std::vector<State> state(nodes.size(), State::unseen);
    std::vector<NodeIndex> path, order;
    order.reserve(nodes.size());
    for (NodeIndex start = 0; start < nodes.size(); ++start) {
        auto i = start;
        while (i != no_parent && state[i] != State::done) {
            if (state[i] == State::visiting)
                throw std::invalid_argument("Cycle in spatial hierarchy");
            state[i] = State::visiting;
            path.push_back(i);
            i = nodes[i].parent;
        }
        // Unwind only the new path. Its highest parent's world will be ready first.
        while (!path.empty()) {
            const auto index = path.back();
            path.pop_back();
            order.push_back(index);
            state[index] = State::done;
        }
    }
    return order;
}

std::vector<Mat4> propagate(std::span<const Node> nodes, std::span<const NodeIndex> order)
{
    std::vector<Mat4> worlds(nodes.size());
    for (auto i : order) {
        const auto& node = nodes[i];
        worlds[i] = node.parent == no_parent ? node.local : compose(worlds[node.parent], node.local);
    }
    return worlds;
}

// Solve for the local linear columns and translation. The identity columns
// travel through the same elimination to measure the inverse infinity norm.
Mat4 solve_local(const Mat4& parent, const Mat4& child)
{
    double scale = 0;
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            scale = std::max(scale, std::abs(double(parent(i, j))));
    if (scale == 0)
        throw std::domain_error("Zero parent linear transform");

    // [ B | I | A_child / scale | (t_child - t_parent) / scale ], B = A_parent / scale.
    double rows[3][10]{};
    double norm = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        double sum = 0;
        for (std::size_t j = 0; j < 3; ++j) {
            rows[i][j] = parent(i, j) / scale;
            sum += std::abs(rows[i][j]);
            rows[i][6 + j] = child(i, j) / scale;
        }
        norm = std::max(norm, sum);
        rows[i][3 + i] = 1;
        rows[i][9] = (double(child(i, 3)) - parent(i, 3)) / scale;
    }

    // Gauss-Jordan elimination with partial pivoting on all seven right-hand sides.
    for (std::size_t k = 0; k < 3; ++k) {
        auto pivot = k;
        for (auto i = k + 1; i < 3; ++i) {
            if (std::abs(rows[i][k]) > std::abs(rows[pivot][k]))
                pivot = i;
        }
        if (rows[pivot][k] == 0)
            throw std::domain_error("Singular parent linear transform");
        if (pivot != k)
            std::swap(rows[pivot], rows[k]);

        const double divisor = rows[k][k];
        for (double& x : rows[k])
            x /= divisor;
        for (std::size_t i = 0; i < 3; ++i) {
            if (i == k)
                continue;
            const double factor = rows[i][k];
            for (std::size_t j = 0; j < 10; ++j)
                rows[i][j] -= factor * rows[k][j];
        }
        for (const auto& row : rows)
            for (double x : row)
                if (!std::isfinite(x))
                    throw std::domain_error("Non-finite parent solve");
    }

    double inverse_norm = 0;
    for (const auto& row : rows) {
        const double sum = std::abs(row[3]) + std::abs(row[4]) + std::abs(row[5]);
        inverse_norm = std::max(inverse_norm, sum);
    }
    const double rcond = 1.0 / (norm * inverse_norm);
    if (!std::isfinite(rcond) || rcond < tolerance)
        throw std::domain_error("Insufficiently conditioned parent linear transform");

    Mat4 local{};
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 4; ++j)
            local(i, j) = checked_float(rows[i][6 + j]);
    local(3, 3) = 1;
    return local;
}

void verify_world(const Mat4& actual, const Mat4& original)
{
    for (std::size_t j = 0; j < 3; ++j) {
        double magnitude = 0, error = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            const double reference = original(i, j);
            magnitude = std::max(magnitude, std::abs(reference));
            error = std::max(error, std::abs(double(actual(i, j)) - reference));
        }
        if (error > tolerance * magnitude)
            throw std::domain_error("Cannot preserve world linear column");
    }
    for (std::size_t i = 0; i < 3; ++i) {
        const double reference = original(i, 3);
        if (std::abs(double(actual(i, 3)) - reference) > tolerance * std::max(1.0, std::abs(reference)))
            throw std::domain_error("Cannot preserve world translation");
    }
}

} // namespace

std::vector<Mat4> compute_world_transforms(std::span<const Node> nodes)
{
    return propagate(nodes, parent_first(nodes));
}

Node reparented_node(std::span<const Node> nodes, NodeIndex child, NodeIndex new_parent,
                     ReparentMode mode)
{
    if (child >= nodes.size() || (new_parent != no_parent && new_parent >= nodes.size()))
        throw std::invalid_argument("Invalid reparenting index");
    if (mode != ReparentMode::keep_local && mode != ReparentMode::keep_world)
        throw std::invalid_argument("Invalid reparenting mode");

    const auto order = parent_first(nodes);
    if (new_parent == nodes[child].parent)
        return nodes[child];
    for (auto i = new_parent; i != no_parent; i = nodes[i].parent) {
        if (i == child)
            throw std::invalid_argument("Reparenting would introduce a cycle");
    }
    if (mode == ReparentMode::keep_local)
        return {new_parent, nodes[child].local};

    const auto worlds = propagate(nodes, order);
    if (new_parent == no_parent)
        return {no_parent, worlds[child]};

    const auto local = solve_local(worlds[new_parent], worlds[child]);
    verify_world(compose(worlds[new_parent], local), worlds[child]);
    return {new_parent, local};
}

} // namespace archetra::spatial
