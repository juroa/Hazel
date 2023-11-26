#include <archetra/math/math.hpp>

#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace archetra::math;

namespace {

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

// These fixtures have coordinates of order 1 to 20 and only a few float operations.
bool close(float actual, float expected)
{
    return std::abs(actual - expected) <= 0.00001f;
}

void expect(Vec4 actual, Vec4 expected, const char* message)
{
    require(close(actual.x, expected.x) && close(actual.y, expected.y) &&
            close(actual.z, expected.z) && close(actual.w, expected.w), message);
}

constexpr float quarter_turn = std::numbers::pi_v<float> / 2;
constexpr float infinity = std::numeric_limits<float>::infinity();
constexpr float largest = std::numeric_limits<float>::max();

void vectors()
{
    require(length({3, -4, 0}) == 5, "3-4-5 length");
    const auto v = normalized({3, -4, 0}).value();
    require(close(v.x, 0.6f) && close(v.y, -0.8f), "unit direction");
    const auto z = cross({1, 0, 0}, {0, 1, 0});
    require(z.z == 1 && dot(z, {2, 3, 4}) == 4, "right-handed basis");
    require(!normalized({}) && !normalized({infinity, 1, 0}), "invalid directions");
    const auto huge = normalized({largest, largest, 0}).value();
    require(close(huge.x, 0.70710678f) && close(huge.y, huge.x), "large direction");
    require(normalized({0, 1e-30f, 0}).value().y == 1, "tiny direction");
}

void transforms()
{
    const auto t = translation({5, -2, 7});
    const auto r = rotation_y(quarter_turn);
    const auto s = scaling({2, 3, 4});
    const Vec4 p{1, 2, 3, 1};
    expect(t * p, {6, 0, 10, 1}, "point translation");
    expect(t * Vec4{1, 2, 3, 0}, {1, 2, 3, 0}, "direction translation");
    expect(s * p, {2, 6, 12, 1}, "nonuniform scaling");
    expect(r * Vec4{1, 0, 0, 0}, {0, 0, -1, 0}, "positive Y rotation");
    expect(rotation_x(quarter_turn) * Vec4{0, 1, 0, 0}, {0, 0, 1, 0}, "positive X rotation");
    expect(t * r * s * p, {17, 4, 5, 1}, "TRS order");
    expect(s * r * t * p, {20, 0, -24, 1}, "reversed order");
    require(t.elements[12] == 5 && t.elements[13] == -2 && t.elements[14] == 7,
            "translation column");
    const Mat4 columns{{1, 2, 3, 4,  5, 6, 7, 8,  9, 10, 11, 12,  13, 14, 15, 16}};
    require(columns(1, 2) == 10, "row, column indexing");
    expect(columns * Vec4{0, 1, 0, 0}, {5, 6, 7, 8}, "select second column");
}

void camera()
{
    // Looking toward -X, camera right points along world -Z.
    const Vec3 eye{3, 2, 1};
    const auto view = look_at(eye, {1, 2, 1}, {1, 2, 0}).value();
    expect(view * Vec4{3, 2, 1, 1}, {0, 0, 0, 1}, "eye at origin");
    expect(view * Vec4{1, 2, 1, 1}, {0, 0, -2, 1}, "target on negative Z");
    expect(view * Vec4{0, 4, -3, 1}, {4, 2, -3, 1}, "camera basis and translation");
    require(!look_at(eye, eye, {0, 1, 0}) && !look_at(eye, {}, {}) &&
            !look_at({}, eye, eye * -2) && !look_at({}, {1, 0, 0}, {1, 1e-8f, 0}) &&
            !look_at({}, {0, infinity, 0}, {0, 1, 0}), "invalid camera basis");
}

void projection()
{
    const auto wide = perspective(quarter_turn, 2, 1, 9).value();
    expect(wide * Vec4{0, 0, -1, 1}, {0, 0, -1, 1}, "near clip plane");
    expect(wide * Vec4{0, 0, -9, 1}, {0, 0, 9, 9}, "far clip plane");
    // At distance 3 a 90-degree vertical field spans 6 units in height.
    const Vec4 corner = wide * Vec4{6, 3, -3, 1};
    require(close(corner.x / corner.w, 1) && close(corner.y / corner.w, 1) &&
            close(corner.z / corner.w, 0.5f), "perspective divide");
    const auto square = perspective(quarter_turn, 1, 1, 9).value();
    expect(square * Vec4{3, 3, -3, 1}, {3, 3, 1.5f, 3}, "square aspect");
    require(!perspective(0, 1, 1, 9) && !perspective(std::numbers::pi_v<float>, 1, 1, 9) &&
            !perspective(1, 0, 1, 9) && !perspective(1, infinity, 1, 9) &&
            !perspective(1, 1, 0, 9) && !perspective(1, 1, 1, 1) &&
            !perspective(1, 1, 9, 1) && !perspective(1, 1, 1, infinity) &&
            !perspective(1, 1, largest / 2, largest), "invalid or unrepresentable frustum");
    const auto large = perspective(1, 1, 1e20f, 3e20f).value();
    require(close(large(2, 3) / 1e20f, -3), "large finite depth coefficient");
}

} // namespace

int main()
{
    try {
        vectors();
        transforms();
        camera();
        projection();
    } catch (const std::exception& error) {
        std::cerr << "Math check failed: " << error.what() << '\n';
        return 1;
    }
}
