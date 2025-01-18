#include <archetra/scene/scene.hpp>
#include <archetra/math/math.hpp>
#include "hierarchy.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace hierarchy;
using archetra::scene::Document;
using archetra::scene::ObjectId;
using archetra::math::translation;

struct Cube {};

struct Instance {
    World world;
    std::map<ObjectId, Entity> entities;

    explicit Instance(const Document& doc, bool reverse = false)
    {
        const auto objects = doc.objects();
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const auto index = reverse ? objects.size() - i - 1 : i;
            entities.emplace(objects[index].id, world.create());
        }
        for (const auto& object : objects) {
            const auto entity = entities.at(object.id);
            std::optional<Entity> parent;
            if (object.parent)
                parent = entities.at(*object.parent);
            world.emplace<SpatialTransform>(entity, object.local, parent);
            if (object.mesh) {
                if (*object.mesh != "cube")
                    throw std::runtime_error("Unknown mesh " + *object.mesh + " on ID " +
                                             std::to_string(object.id.value));
                world.emplace<Cube>(entity);
            }
        }
    }
};

struct LoadedScene {
    Document document;
    Instance instance;

    explicit LoadedScene(const std::filesystem::path& path)
        : document(Document::load(path)), instance(document)
    {
        (void)world_transforms(instance.world);
    }
};

struct SceneSlot {
    std::unique_ptr<LoadedScene> active;
    std::optional<ObjectId> selection;

    void open(const std::filesystem::path& path)
    {
        auto next = std::make_unique<LoadedScene>(path);
        active.swap(next);
        selection.reset();
    }
};

void require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

Mat4 pose(const WorldSnapshot& snapshot, Entity entity)
{
    const auto it = std::ranges::find(snapshot.entities, entity);
    require(it != snapshot.entities.end(), "missing runtime participant");
    return snapshot.transforms[it - snapshot.entities.begin()];
}

void compare(const Document& doc, const Instance& instance)
{
    const auto runtime = world_transforms(instance.world);
    const auto authored = doc.world_transforms();
    require(runtime.entities.size() == authored.size(), "participant count");
    for (std::size_t i = 0; i < authored.size(); ++i) {
        const auto& object = doc.objects()[i];
        const auto entity = instance.entities.at(object.id);
        require(pose(runtime, entity).elements == authored[i].elements, "mapped world");
        require(instance.world.has<Cube>(entity) == object.mesh.has_value(), "marker");
    }
}

void exercise(const std::filesystem::path& path)
{
    Document source;
    const auto block = source.create("block", translation({2, 0, 0}), {}, "cube");
    const auto rail = source.create("rail", translation({10, 0, 0}));
    source.reparent(block, rail, ReparentMode::keep_local);
    source.save(path);

    SceneSlot slot;
    slot.open(path);
    auto& active = *slot.active;
    slot.selection = block;
    auto& first = active.instance;
    const Instance second(active.document, true);
    compare(active.document, first);
    compare(active.document, second);
    require(first.entities.at(block) == second.entities.at(rail), "coincident handles");

    first.world.try_get<SpatialTransform>(first.entities.at(rail))->local = translation({20, 0, 0});
    const auto moved = [&] {
        return pose(world_transforms(first.world), first.entities.at(block))(0, 3) == 22;
    };
    require(moved() && active.document.world_transforms()[0](0, 3) == 12, "independent motion");
    compare(active.document, second);

    // Fail on the last object's mesh after both runtime transforms were installed.
    source.set_mesh(rail, "unknown");
    source.save(path);
    const auto original = first.entities;
    try {
        slot.open(path);
        throw std::logic_error("accepted unresolved mesh");
    } catch (const std::runtime_error& e) {
        const std::string_view message = e.what();
        require(message.find("unknown") != message.npos && message.find("ID 2") != message.npos,
                "missing mesh or ID diagnostic");
    }
    require(slot.active.get() == &active && slot.selection == block &&
            first.entities == original && moved() && !active.document.find(rail)->mesh,
            "partial replacement");

    source.set_mesh(rail, {});
    source.set_local(rail, translation({30, 0, 0}));
    source.save(path);
    slot.open(path);
    require(!slot.selection && slot.active->document.world_transforms()[0](0, 3) == 32,
            "replacement retained old selection or data");
    compare(slot.active->document, slot.active->instance);
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "supply a scratch file");
        exercise(argv[1]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
