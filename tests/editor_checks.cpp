#include "editing.hpp"
#include "workspace.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace editor;
namespace fs = std::filesystem;

void check(bool ok, const char* why)
{
    if (!ok)
        throw std::runtime_error(why);
}

std::string bytes(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void deep_tree(const fs::path& file)
{
    constexpr std::uint64_t first = 100;
    constexpr int count = 128;
    std::ofstream out(file);
    out << "ArchetraScene 1 " << first + count - 1 << ' ' << count << '\n';
    for (int i = 0; i < count; ++i)
        out << first + i << ' ' << (i == count - 1 ? 0 : first + i + 1)
            << " - 1 0 0 0 0 1 0 0 0 0 1 0 Node\n";
    out.close();
    auto document = scene::Document::load(file);
    const auto rows = hierarchy(document);
    check(rows.size() == count, "missing rows");
    for (int i = 0; i < count; ++i)
        check(rows[i].depth == i && rows[i].index == std::size_t(count - 1 - i),
              "forward parent traversal");
}

void workspace()
{
    Columns columns;
    do {
        const auto layout = columns.arrange(1280, 820, 20, false);
        float left = 0;
        for (Panel p : columns.order) {
            const auto body = layout.bodies[p];
            check(body.left == left && layout.hit(left, 60) == p && layout.hit(left, 400) == p,
                  "title and body share a boundary");
            left = body.right;
        }
        check(left == 1280 && layout.bodies[scene_panel].width() == 694, "scene remainder");
        columns.open[hierarchy_panel] = columns.open[inspector_panel] = false;
        const auto folded = columns.arrange(1280, 820, 20, false);
        for (Panel p : columns.order)
            check(folded.hit(folded.titles[p].left, 60) == p, "folded title lost");
        check(folded.bodies[scene_panel].width() == 1280, "folded view");
        columns.swap(inspector_panel, hierarchy_panel);
        check(columns.open[hierarchy_panel] && columns.open[inspector_panel], "exchange reopens sides");
        columns.swap(hierarchy_panel, inspector_panel);
    } while (std::next_permutation(columns.order.begin(), columns.order.end()));

    const auto play = columns.arrange(500, 50, 24, true);
    check(play.bodies[scene_panel].width() == 500 &&
          !viewport_pixels(play.bodies[scene_panel], 500, 50, 750, 75), "zero-height playback");
    const auto pixels = viewport_pixels({3, 5, 12, 17}, 20, 20, 30, 30);
    check(pixels.x == 5 && pixels.y == 4 && pixels.width == 13 && pixels.height == 18,
          "round edges before subtracting, GL origin");

    Camera camera;
    const auto eye = [&] { return camera.target - camera.forward() * camera.distance; };
    const auto start = eye();
    camera.turn(45, 30, true);
    check(math::length(eye() - start) < 1e-5f && math::length(camera.target) > 0.5f, "fixed eye");
    const auto target = camera.target;
    camera.turn(-30, 45, false);
    check(math::length(camera.target - target) == 0 && math::length(eye() - start) > 0.5f, "orbit");
    camera.move(1, 1, 1, true, 20);
    check(std::abs(math::length(camera.target - target) - 0.45f) < 1e-5f, "bounded diagonal boost");
}

void affine()
{
    Editor e;
    auto local = math::translation({2,3,4});
    local(0,1) = 1;
    local(1,1) = -2;
    auto id = e.document.create("shear", local);
    auto parent = e.document.create("stretch", math::scaling({2,1,1}));
    auto singular = e.document.create("zero", math::scaling({0,1,1}));
    e.selection = id;
    e.begin(Edit::parent);
    e.draft.parent = singular;
    e.draft.keep_world = true;
    check(!e.apply() && e.draft.parent == singular && !e.dirty, "singular solve");
    e.draft.parent = parent;
    check(e.apply() && e.document.world_transforms()[0].elements == local.elements, "keep world");
    e.begin(Edit::transform);
    e.draft.transform.degrees[2] = "90";
    e.draft.transform.factors = {"2","3","1"};
    check(e.apply(), "affine edit");
    const auto b = e.document.find(id)->local;
    check(std::abs(b(0,0)) < 1e-6f && b(1,0) == 1 && b(0,1) == 6 && b(1,1) == 1.5f &&
          b(0,3) == 1 && b(1,3) == 3, "rotated reflected shear");
    e.dirty = false;
    e.begin(Edit::transform);
    check(e.apply() && !e.dirty, "idle edit");
    e.begin(Edit::transform);
    e.draft.transform.position[0] = "bad";
    check(!e.apply() && !e.dirty, "invalid field");
    e.draft.transform.position[0] = "1.25";
    check(e.apply(), "translation");
    auto expected = b;
    expected(0,3) = 1.25f;
    check(e.document.find(id)->local.elements == expected.elements, "basis changed");
    e.begin(Edit::transform);
    e.draft.transform.factors[1] = "0";
    check(e.apply() && e.document.find(id)->local(0,1) == 0, "collapse");
    e.begin(Edit::transform);
    e.draft.transform.reset_basis = true;
    check(e.apply() && e.document.find(id)->local.elements == math::translation({1.25f,3,4}).elements,
          "reset basis");
    e.begin(Edit::transform);
    e.draft.transform.degrees = {"90","90","90"};
    e.draft.transform.factors = {"-2","3","4"};
    check(e.apply(), "multi-axis rotation");
    const auto rotated = e.document.find(id)->local;
    check(rotated(2,0) == 2 && rotated(1,1) == 3 && rotated(0,2) == 4 &&
          rotated(0,3) == 1.25f, "parent axis order");

    Editor overflow;
    auto root = overflow.document.create("root", math::translation({}));
    (void)overflow.document.create("child", math::scaling({3e38f,1,1}), root);
    overflow.selection = root;
    overflow.begin(Edit::transform);
    overflow.draft.transform.factors[0] = "2";
    check(!overflow.apply() && !overflow.dirty && overflow.document.find(root)->local(0,0) == 1 &&
          overflow.document.world_transforms()[1](0,0) == 3e38f, "descendant overflow");
}

void workflow(const fs::path& file)
{
    Editor e;
    const std::string name = "Pivot Arm";
    e.begin(Edit::root);
    e.draft.text = name;
    e.begin(Edit::close);
    check(e.draft.edit == Edit::root && !e.done && e.apply(), "pending close guard");
    const auto root = *e.selection;
    e.begin(Edit::mesh);
    e.draft.text = "external";
    check(e.apply(), "unknown mesh");
    e.begin(Edit::child);
    e.draft.text = name;
    e.draft.cube = true;
    check(e.apply(), "child");
    const auto child = *e.selection;
    e.begin(Edit::mesh);
    e.draft.text.clear();
    check(e.apply() && !e.document.find(child)->mesh, "clear mesh");
    e.begin(Edit::mesh);
    e.draft.text = "cube";
    check(e.apply(), "restore cube");
    e.begin(Edit::parent);
    e.draft.parent.reset();
    check(e.apply() && !e.document.find(child)->parent, "detach");
    e.begin(Edit::parent);
    e.draft.parent = root;
    check(e.apply(), "attach");
    e.selection = root;
    e.begin(Edit::parent);
    e.draft.parent = child;
    check(!e.apply() && e.selection == root && !e.document.find(root)->parent, "cycle");
    e.cancel();
    e.begin(Edit::erase);
    check(!e.apply() && e.selection == root && e.document.objects().size() == 2, "non-leaf");
    e.cancel();
    e.begin(Edit::save);
    check(e.draft.edit == Edit::save_as, "untitled save");
    e.draft.text = utf8(file);
    if (!e.apply())
        check(e.draft.confirm && e.apply(), "overwrite");
    const auto original = bytes(file);
    auto reader = scene::Document::load(file);
    check(reader.find(root)->mesh == "external" && reader.find(child)->mesh == "cube" &&
          reader.find(child)->name == name && reader.find(child)->parent == root, "independent read");

    e.selection = child;
    for (auto edit : {Edit::rename, Edit::mesh, Edit::parent, Edit::transform}) {
        e.begin(edit);
        check(e.apply() && !e.dirty && e.selection == child && e.draft.edit == Edit::none,
              "unchanged object draft");
    }
    e.begin(Edit::erase);
    check(e.apply() && !e.selection, "leaf removal");
    e.selection = root;
    e.begin(Edit::rename);
    e.draft.text = "Changed";
    check(e.apply(), "rename");
    e.begin(Edit::save_as);
    check(!e.apply() && e.draft.confirm, "replacement confirmation");
    e.cancel();
    e.begin(Edit::save_as);
    e.draft.text = utf8(file / "nested.scene");
    check(!e.apply() && e.path == file && e.dirty && bytes(file) == original, "save failure");
    e.cancel();
    const auto directory = file.parent_path() / "existing-directory";
    fs::create_directories(directory);
    e.begin(Edit::save_as);
    e.draft.text = utf8(directory);
    check(!e.apply() && e.draft.confirm && !e.apply() && !e.error.empty() &&
          e.draft.text == utf8(directory) && fs::is_directory(directory) &&
          e.selection == root && e.path == file && e.dirty && bytes(file) == original,
          "late replacement failure");
    e.cancel();
    e.begin(Edit::close);
    check(e.draft.confirm && !e.done, "dirty close");
    e.cancel();
    e.begin(Edit::open);
    e.draft.text = utf8(file / "missing.scene");
    check(!e.apply() && e.draft.confirm && !e.apply() && e.dirty && e.path == file &&
          e.selection == root && e.document.find(root)->name == "Changed", "failed discard/open");
    e.draft.text = utf8(file);
    check(!e.apply() && e.draft.confirm && e.apply() && !e.selection && !e.dirty &&
          e.document.find(root)->name == name && e.generation == 1, "reused IDs");
    check(e.document.create("next", math::translation({})).value == 3, "ID counter");
}

int main(int argc, char** argv)
{
    try {
        check(argc == 2, "need scratch directory");
        const fs::path dir(argv[1]);
        fs::create_directories(dir);
        deep_tree(dir / "deep.scene");
        workspace();
        affine();
        workflow(dir / "test_scene.scene");
        check(pixel_edge(333, 800, 1200) == 500 && pixel_edge(-1, 10, 20) == 0 &&
              pixel_edge(5, 0, 50) == 0 && pixel_edge(11, 10, 20) == 20, "DPI edges");
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
