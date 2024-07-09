#include "spatial_reference.hpp"

#include <iostream>
#include <numbers>

namespace {

using namespace spatial_tests;
using enum ReparentMode;
namespace math = archetra::math;
using Forest = std::vector<Node>;

const auto identity = math::scaling({1, 1, 1});
constexpr float largest = (std::numeric_limits<float>::max)();
constexpr float tiny = std::numeric_limits<float>::denorm_min();

Mat4 offset(float x, float y = 0, float z = 0)
{
    return math::translation({x, y, z});
}

Mat4 uniform(float s)
{
    return math::scaling({s, s, s});
}

void expect_matrix(const Mat4& actual, const Mat4& expected, double absolute = 0)
{
    for (std::size_t i = 0; i < 16; ++i)
        require(std::abs(double(actual.elements[i]) - expected.elements[i]) <= absolute,
                "unexpected matrix coefficient");
    require(actual(3, 0) == 0 && actual(3, 1) == 0 && actual(3, 2) == 0 &&
            actual(3, 3) == 1, "affine row");
}

template<class Error>
void rejects(const Forest& nodes, auto operation)
{
    const auto before = nodes;
    try {
        operation();
    } catch (const Error&) {
        unchanged(nodes, before);
        return;
    }
    throw std::runtime_error("expected rejection");
}

void invalid_forest(const Forest& nodes)
{
    rejects<std::invalid_argument>(nodes, [&] { (void)compute_world_transforms(nodes); });
    for (auto mode : {keep_local, keep_world})
        rejects<std::invalid_argument>(nodes, [&] {
            (void)reparented_node(nodes, 0, no_parent, mode);
        });
}

void propagation()
{
    require(compute_world_transforms({}).empty(), "empty forest");
    auto root = offset(7, 8, 9);
    root(0, 0) = 2;
    root(1, 1) = 3;
    root(2, 2) = 4;
    const Forest nodes{
        {3, math::rotation_y(std::numbers::pi_v<float> / 4)},
        {4, offset(1, 2, 3)}, {3, offset(1, -2, 3)}, {no_parent, root},
        {no_parent, math::scaling({-2, 0, 1})}, {2, uniform(0)}, {no_parent, identity}
    };
    const auto before = nodes;
    const auto world = compute_world_transforms(nodes);
    unchanged(nodes, before);
    require(world.size() == nodes.size(), "world count");
    // S * Ry(45 degrees) has non-orthogonal first and third columns.
    const float r = std::numbers::sqrt2_v<float>;
    auto sheared = offset(7, 8, 9);
    sheared(0, 0) = r;
    sheared(0, 2) = r;
    sheared(1, 1) = 3;
    sheared(2, 0) = -2 * r;
    sheared(2, 2) = 2 * r;
    expect_matrix(world[0], sheared, 5e-7);
    auto flattened = math::scaling({-2, 0, 1});
    flattened(0, 3) = -2;
    flattened(2, 3) = 3;
    expect_matrix(world[1], flattened);
    auto shifted = root;
    shifted(0, 3) = 9;
    shifted(1, 3) = 2;
    shifted(2, 3) = 21;
    expect_matrix(world[2], shifted);
    expect_matrix(world[3], root);
    auto collapsed = uniform(0);
    collapsed(0, 3) = 9;
    collapsed(1, 3) = 2;
    collapsed(2, 3) = 21;
    expect_matrix(world[4], nodes[4].local);
    expect_matrix(world[5], collapsed);
    expect_matrix(world[6], identity);
    expect_matrix(compute_world_transforms(Forest{{no_parent, root}}).front(), root);

    invalid_forest({{no_parent, identity}, {2, identity}});
    invalid_forest({{0, identity}});
    invalid_forest({{1, identity}, {0, identity}});
    invalid_forest({{no_parent, root}, {3, root}, {1, root}, {2, root}});
    for (float bad : {std::numeric_limits<float>::quiet_NaN(),
                      std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()}) {
        for (auto index : {0, 6, 14, 15}) {
            auto m = identity;
            m.elements[index] = bad;
            invalid_forest({{no_parent, root}, {no_parent, m}});
        }
    }
    for (std::size_t j = 0; j < 4; ++j) {
        auto m = identity;
        m(3, j) = j == 3 ? std::nextafter(1.f, 2.f) : tiny;
        invalid_forest({{no_parent, root}, {0, m}});
    }
    invalid_forest({{no_parent, math::perspective(1, 2, 1, 10).value()}});
}

void deep_chain()
{
    constexpr std::size_t n = 2048;
    Forest nodes(n, {no_parent, offset(1)});
    for (std::size_t i = 0; i + 1 < n; ++i)
        nodes[i].parent = i + 1;
    const auto world = compute_world_transforms(nodes);
    require(world.size() == n, "deep chain length");
    for (std::size_t i = 0; i < n; ++i)
        expect_matrix(world[i], offset(static_cast<float>(n - i)));
    nodes.back().parent = 0;
    invalid_forest(nodes);
}

void local_changes()
{
    auto local = offset(1, 2, 3);
    local(0, 1) = -0.75f;
    const Forest nodes{{no_parent, identity}, {0, local}, {1, identity},
                       {0, identity}, {no_parent, uniform(0)}};
    const auto before = nodes;
    const auto move = [&](NodeIndex child, NodeIndex parent) {
        const auto result = reparented_node(nodes, child, parent, keep_local);
        const Node expected{parent, nodes[child].local};
        unchanged({&result, 1}, {&expected, 1});
    };
    move(1, 3);
    move(1, 4);
    move(1, no_parent);
    move(4, 2);
    move(1, 0);
    unchanged(nodes, before);
    for (auto mode : {keep_local, keep_world}) {
        const auto reject = [&](NodeIndex child, NodeIndex parent) {
            rejects<std::invalid_argument>(nodes, [&] {
                (void)reparented_node(nodes, child, parent, mode);
            });
        };
        reject(0, 0);
        reject(0, 1);
        reject(0, 2);
        reject(no_parent, 1);
        reject(nodes.size(), no_parent);
        reject(0, nodes.size());
    }
}

// Two independent roots make their original worlds known exactly.
Mat4 attach(Mat4 parent, Mat4 child)
{
    const Forest nodes{{no_parent, parent}, {no_parent, child}};
    const auto before = nodes;
    const auto result = reparented_node(nodes, 1, 0, keep_world);
    unchanged(nodes, before);
    require(result.parent == 0, "new parent");
    check_world(product(coefficients(parent), result.local, true), coefficients(child));
    return result.local;
}

template<class Error>
void reject_attachment(Mat4 parent, Mat4 child)
{
    const Forest nodes{{no_parent, parent}, {no_parent, child}};
    rejects<Error>(nodes, [&] { (void)reparented_node(nodes, 1, 0, keep_world); });
}

void world_changes()
{
    expect_matrix(attach(offset(10, -2, 5), offset(1, 1, 1)), offset(-9, 3, -4));
    // Cyclic axis permutation requires two row swaps, including the RHS.
    auto parent = uniform(0);
    parent(0, 1) = parent(1, 2) = parent(2, 0) = 1;
    parent(0, 3) = 10;
    parent(1, 3) = 20;
    parent(2, 3) = 30;
    auto expected = uniform(0);
    expected(0, 2) = expected(1, 0) = expected(2, 1) = 1;
    expected(0, 3) = 3;
    expected(1, 3) = 1;
    expected(2, 3) = 2;
    expect_matrix(attach(parent, offset(11, 22, 33)), expected);

    auto shear = math::scaling({2, -4, 1});
    shear(0, 1) = 3;
    auto inverse = math::scaling({0.5f, -0.25f, 1});
    inverse(0, 1) = 0.375f;
    expect_matrix(attach(shear, identity), inverse);
    expect_matrix(attach(shear, uniform(0)), uniform(0));

    const Forest nodes{{no_parent, offset(2)}, {0, offset(3)}, {1, offset(1)}, {no_parent, offset(9)}};
    auto changed = nodes;
    changed[1] = reparented_node(nodes, 1, 3, keep_world);
    expect_matrix(changed[1].local, offset(-4));
    expect_matrix(compute_world_transforms(changed)[2], offset(6));
    changed[1] = reparented_node(changed, 1, no_parent, keep_world);
    require(changed[1].parent == no_parent, "detach");
    expect_matrix(changed[1].local, offset(5));
    const Forest singular{{no_parent, uniform(0)}, {0, offset(3)}};
    expect_matrix(reparented_node(singular, 1, 0, keep_world).local, offset(3));
    expect_matrix(reparented_node(singular, 1, no_parent, keep_world).local, uniform(0));
}

void conditioning()
{
    reject_attachment<std::domain_error>(uniform(0), identity);
    reject_attachment<std::domain_error>(math::scaling({0, 1, 1}), identity);
    auto dependent = identity;
    dependent(1, 0) = 2;
    dependent(0, 1) = 0.5f;
    reject_attachment<std::domain_error>(dependent, identity);
    reject_attachment<std::domain_error>(math::scaling({1e-8f, 1, 1}), identity);

    for (float s : {1e-12f, 1.f, 1e12f}) {
        reject_attachment<std::domain_error>(math::scaling({s * 1e-7f, s, s}), identity);
        (void)attach(math::scaling({s * 1e-3f, s, s}), identity);
    }
    for (float s : {1e-30f, 1e30f, -2.f})
        (void)attach(uniform(s), identity);
}

void numerical_limits()
{
    const Forest nodes{{no_parent, uniform(largest)}, {0, uniform(2)},
                       {no_parent, identity}, {no_parent, identity}};
    rejects<std::overflow_error>(nodes, [&] { (void)compute_world_transforms(nodes); });
    // The overflowing tree is unrelated to the proposed change.
    rejects<std::overflow_error>(nodes, [&] { (void)reparented_node(nodes, 2, 3, keep_world); });
    expect_matrix(reparented_node(nodes, 1, 0, keep_world).local, uniform(2));
    expect_matrix(reparented_node(nodes, 2, 3, keep_local).local, identity);
    reject_attachment<std::overflow_error>(uniform(0.5f), uniform(largest));
    reject_attachment<std::overflow_error>(offset(-largest), offset(largest));

    auto parent = identity;
    parent(0, 0) = parent(0, 1) = largest;
    auto child = identity;
    child(0, 0) = 2;
    child(1, 0) = -2;
    auto expected = parent;
    expected(0, 0) = 0;
    expected(1, 0) = -2;
    expect_matrix(compute_world_transforms(Forest{{no_parent, parent}, {0, child}})[1], expected);

    const Forest small{{no_parent, uniform(tiny * 2)}, {0, uniform(0.5f)}, {1, uniform(0.25f)}};
    const auto world = compute_world_transforms(small);
    expect_matrix(world[1], uniform(tiny));
    expect_matrix(world[2], uniform(0));
    expect_matrix(attach(identity, uniform(tiny)), uniform(tiny));
    reject_attachment<std::domain_error>(uniform(1e30f), uniform(1e-30f));
    reject_attachment<std::domain_error>(offset(1e20f), offset(1));
}

} // namespace

int main()
{
    try {
        propagation();
        deep_chain();
        local_changes();
        world_changes();
        conditioning();
        numerical_limits();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
