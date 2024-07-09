#include <archetra/spatial/spatial.hpp>

#include <iomanip>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace math = archetra::math;
namespace spatial = archetra::spatial;
using spatial::ReparentMode;

int main()
{
    constexpr spatial::NodeIndex shoulder = 0, elbow = 1, wrist = 2, tip = 3;
    const auto upper_arm = math::translation({2, 0, 0});
    std::vector<spatial::Node> nodes{
        {spatial::no_parent, math::translation({1, 0, 0})},
        {shoulder, upper_arm},
        {elbow, math::translation({1, 0, 0})},
        {wrist, math::translation({0.5f, 0, 0})},
    };

    std::cout << std::fixed << std::setprecision(2);
    const auto report = [&](const char* label) {
        const auto worlds = spatial::compute_world_transforms(nodes);
        std::cout << label << "  tip = (" << worlds[tip](0, 3) << ", "
                  << worlds[tip](1, 3) << ", " << worlds[tip](2, 3) << ")\n";
    };

    report("Straight");
    nodes[elbow].local = upper_arm * math::rotation_y(std::numbers::pi_v<float> / 2);
    report("Elbow at 90 degrees");

    try {
        (void)spatial::reparented_node(nodes, shoulder, tip, ReparentMode::keep_local);
        return 1;
    } catch (const std::invalid_argument& e) {
        std::cout << "Rejected shoulder under tip: " << e.what() << '\n';
    }

    nodes[wrist] = spatial::reparented_node(nodes, wrist, shoulder, ReparentMode::keep_local);
    report("Wrist under shoulder, keep local");
    nodes[wrist] = spatial::reparented_node(nodes, wrist, elbow, ReparentMode::keep_world);
    report("Wrist under elbow, keep world");
    nodes[wrist] = spatial::reparented_node(nodes, wrist, spatial::no_parent, ReparentMode::keep_world);
    report("Wrist detached, keep world");
}
