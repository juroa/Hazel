#pragma once

#include <archetra/ecs/world.hpp>
#include <archetra/scene/scene.hpp>

#include <span>
#include <vector>

namespace scene_runtime {

struct CubePose {
    archetra::scene::ObjectId id;
    archetra::math::Mat4 world;
};

class Instance {
public:
    explicit Instance(const archetra::scene::Document&);
    // Discard the instance if simulation fails. The next advance invalidates the span.
    void advance(double seconds);
    [[nodiscard]] std::span<const CubePose> cubes() const noexcept { return poses_; }

private:
    archetra::ecs::World world_;
    std::vector<CubePose> poses_;
    double fraction_{};
    int phase_{};

    void extract();
};

} // namespace scene_runtime
