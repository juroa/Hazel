#include <archetra/scene/scene.hpp>

#include <archetra/math/math.hpp>

#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    try {
        if (argc != 2)
            throw std::invalid_argument("Usage: scene_roundtrip <new-output.scene>");
        const std::filesystem::path path = argv[1];
        if (std::filesystem::symlink_status(path).type() != std::filesystem::file_type::not_found)
            throw std::runtime_error("Choose a new output path. This example never replaces a file.");

        using archetra::math::translation;
        archetra::scene::Document scene;
        const auto rail = scene.create("Left rail", translation({10, 0, 0}));
        const auto block = scene.create("Block", translation({0, 0, 0}), rail);
        scene.rename(block, "Sliding block");
        scene.set_mesh(block, "cube");
        scene.set_local(block, translation({2, 0, 0}));
        scene.save(path);

        const auto reopened = archetra::scene::Document::load(path);
        const auto objects = reopened.objects();
        const auto worlds = reopened.world_transforms();
        if (objects.size() != 2 || objects[0].id != rail || objects[1].id != block ||
            objects[1].parent != rail || objects[1].mesh != "cube" || worlds[1](0, 3) != 12)
            throw std::runtime_error("Reopened rail assembly differs");
        for (std::size_t i = 0; i < objects.size(); ++i)
            std::cout << objects[i].id.value << ' ' << objects[i].name
                      << " world x = " << worlds[i](0, 3) << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
