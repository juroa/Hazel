#include "frame_clock.hpp"
#include "instance.hpp"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <type_traits>

using namespace archetra;
using scene_runtime::Instance;
static_assert(!std::is_move_constructible_v<Instance>);

void check(bool ok, const char* why)
{
    if (!ok)
        throw std::runtime_error(why);
}

std::string read(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void exercise(const std::filesystem::path& path)
{
    constexpr auto file =
        "ArchetraScene 1 25 3\n"
        "7 18 cube 1 0 0 2 0 1 0 2 0 0 1 0 Carriage\n"
        "18 0 - 2 0.5 0 4 0 -1 0 3 0 0 0 0 Frame\n"
        "21 0 cube 1 0 0 1 0 1 0 -2 0 0 1 3 Beacon\n";
    std::ofstream(path, std::ios::binary) << file;
    auto doc = scene::Document::load(path);
    Instance active(doc), disk(scene::Document::load(path));
    doc.set_local({7}, math::translation({2,1,0}));
    Instance changed(doc);
    check(changed.cubes()[0].world(1,3) == 2 && active.cubes()[0].world(1,3) == 1, "later document edits");
    auto pose = [&](float dy) {
        const auto cubes = active.cubes();
        check(cubes.size() == 2 && cubes[0].id.value == 7 &&
              cubes[1].id.value == 21, "object mapping");
        const auto& m = cubes[0].world;
        check(m(0,3) == 9 && m(1,3) == 1 + dy && m(2,3) == 0 &&
              m(0,1) == 0.5f && m(1,1) == -1 && m(2,2) == 0, "child world");
        check(cubes[1].world(1,3) == -2 + dy, "second root");
    };
    pose(0);
    for (float dy : {0.5f, 0.f, -0.5f, 0.f}) {
        for (int tick = 0; tick < 60; ++tick)
            active.advance(1.0 / 60);
        pose(dy);
        check(disk.cubes()[0].world(1,3) == 1, "independent world");
    }
    active.advance(0.5 / 60);
    pose(0);
    active.advance(12); // Clamp to 15 ticks, take 8, retain half a tick.
    for (int i = 0; i < 51; ++i)
        active.advance(1.0 / 60);
    check(active.cubes()[0].world(1,3) < 1.5f, "step cap");
    active.advance(0.5 / 60);
    pose(0.5f);
    using namespace std::chrono;
    scene_runtime::FrameClock clock;
    const steady_clock::time_point t{};
    check(clock.elapsed(t) == 0 && clock.elapsed(t + 100ms) == 0.1, "sample");
    clock.suspend();
    check(clock.elapsed(t + 10s) == 0, "resume");
    check(read(path) == file, "file changed");
    doc.set_mesh({7}, "other");
    try {
        Instance invalid(doc);
        throw std::runtime_error("accepted unsupported mesh");
    } catch (const std::invalid_argument& error) {
        const std::string msg = error.what();
        check(msg.find("ID 7") != msg.npos && msg.find("other") != msg.npos, "missing diagnostic");
    }
    scene::Document empty;
    check(Instance(empty).cubes().empty(), "empty");
    (void)empty.create("node", math::translation({}));
    Instance nodes(empty);
    nodes.advance(0.1);
    check(nodes.cubes().empty(), "meshless");
}

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "need scratch file");
        exercise(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
