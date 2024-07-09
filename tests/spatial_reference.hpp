#pragma once

#include <archetra/spatial/spatial.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace spatial_tests {

using namespace archetra::spatial;
using archetra::math::Mat4;

inline void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

inline void unchanged(std::span<const Node> nodes, std::span<const Node> before)
{
    require(nodes.size() == before.size(), "node count changed");
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        require(nodes[i].parent == before[i].parent, "input parent changed");
        for (std::size_t j = 0; j < 16; ++j) {
            require(std::bit_cast<std::uint32_t>(nodes[i].local.elements[j]) ==
                    std::bit_cast<std::uint32_t>(before[i].local.elements[j]), "input value changed");
        }
    }
}

// Row-major 4x4 double multiplication, optionally rounded to float at each step.
inline std::array<double, 16> product(const std::array<double, 16>& left, const Mat4& right,
                                      bool round_level)
{
    std::array<double, 16> result{};
    for (std::size_t row = 0; row < 4; ++row)
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t col = 0; col < 4; ++col)
                result[4 * row + col] += left[4 * row + k] * right(k, col);

    if (round_level) {
        for (auto& value : result) {
            require(std::abs(value) <= (std::numeric_limits<float>::max)(), "reference overflow");
            value = static_cast<float>(value);
        }
    }
    return result;
}

inline std::array<double, 16> coefficients(const Mat4& m)
{
    std::array<double, 16> values{};
    for (std::size_t i = 0; i < 16; ++i)
        values[i] = m(i / 4, i % 4);
    return values;
}

// Return the largest error as a fraction of the allowed error budget.
inline double check_world(const std::array<double, 16>& actual, const std::array<double, 16>& ref)
{
    constexpr double tau = 64.0 * std::numeric_limits<float>::epsilon();
    double worst = 0;
    for (std::size_t j = 0; j < 4; ++j) {
        const double column = std::max({std::abs(ref[j]), std::abs(ref[j + 4]), std::abs(ref[j + 8])});
        for (std::size_t i : {j, j + 4, j + 8}) {
            const double limit = tau * (j == 3 ? std::max(1.0, std::abs(ref[i])) : column);
            const double error = std::abs(actual[i] - ref[i]);
            require(error <= limit, "recomposed world outside tolerance");
            if (limit > 0)
                worst = std::max(worst, error / limit);
        }
        require(actual[12 + j] == (j == 3 ? 1 : 0), "non-affine output");
    }
    return worst;
}

} // namespace spatial_tests
