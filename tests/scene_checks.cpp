#include <archetra/scene/scene.hpp>

#include <archetra/math/math.hpp>
#include <archetra/spatial/spatial.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using namespace archetra::math;
using namespace archetra::scene;
using archetra::spatial::ReparentMode;
namespace fs = std::filesystem;

const fs::path input = "input.scene", output = "output.scene";

void require(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void write(const fs::path& path, std::string_view text)
{
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    require(bool(file), "fixture write");
}

std::string read(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    require(bool(file), "fixture read");
    return {std::istreambuf_iterator<char>(file), {}};
}

// Serialized output captures both object records and last_id.
template<class Error>
void reject(const Document& active, auto operation)
{
    active.save(output);
    const auto before = read(output);
    try {
        operation();
    } catch (const Error&) {
        active.save(output);
        require(read(output) == before, "rejection changed document");
        return;
    }
    throw std::runtime_error("expected rejection");
}

void identity()
{
    Document doc;
    require(!doc.find({0}) && doc.world_transforms().empty(), "empty document");
    const auto unit = translation({});
    const auto first = doc.create("same", unit);
    const auto last = doc.create(doc.find(first)->name, unit);
    doc.erase_leaf(last);
    doc.erase_leaf(first);
    doc.save(output);
    doc = Document::load(output);
    require(doc.create("next", unit).value == 3, "reused deleted ID");

    write(input, "ArchetraScene 1 120 3\r\n"
                 "7 42 cube 1 0 0 2 0 1 0 0 0 0 1 0 Sliding block\r\n"
                 "120 0 - 1 0 0 4 0 1 0 0 0 0 1 0 Right rail\n"
                 "42 0 - 1 0 0 10 0 1 0 0 0 0 1 0 Left rail\n");
    doc = Document::load(input);
    require(doc.objects()[1].id.value == 42 && doc.world_transforms()[0](0, 3) == 12,
            "forward parent and sorted worlds");
    doc.erase_leaf({120});
    doc.save(output);
    doc = Document::load(output);
    require(doc.create("next", unit).value == 121, "sparse counter");
}

void edits()
{
    Document doc;
    const auto root = doc.create("root", scaling({2, 1, 1}));
    const auto rotation = rotation_y(std::numbers::pi_v<float> / 4);
    const auto arm = doc.create("arm", rotation);
    doc.reparent(arm, root, ReparentMode::keep_world);
    const auto shear = doc.find(arm)->local;
    const auto product = shear(0, 0) * shear(0, 2) + shear(2, 0) * shear(2, 2);
    require(std::abs(product + 0.375f) < 1e-6f, "lost affine shear");
    doc.save(output);
    doc = Document::load(output);
    require(doc.find(arm)->local.elements == shear.elements, "shear persistence");
    reject<std::logic_error>(doc, [&] { doc.erase_leaf(root); });
    reject<std::invalid_argument>(doc, [&] { doc.reparent(root, arm, ReparentMode::keep_local); });
    doc.reparent(arm, {}, ReparentMode::keep_world);
    require(!doc.find(arm)->parent && doc.find(arm)->local.elements == rotation.elements,
            "detached world");
    doc.set_local(root, scaling({0, 1, 1}));
    reject<std::domain_error>(doc, [&] { doc.reparent(arm, root, ReparentMode::keep_world); });
    doc.reparent(arm, root, ReparentMode::keep_local);
    doc.reparent(arm, root, ReparentMode::keep_world);
    require(doc.find(arm)->local.elements == rotation.elements, "unchanged singular parent");

    const auto unit = translation({});
    reject<std::invalid_argument>(doc, [&] { doc.set_local(root, {}); });
    reject<std::invalid_argument>(doc, [&] { doc.set_mesh(arm, "-"); });
    reject<std::invalid_argument>(doc, [&] { doc.rename(arm, ""); });
    reject<std::invalid_argument>(doc, [&] { doc.rename(arm, std::string(256, 'a')); });
    reject<std::invalid_argument>(doc, [&] { doc.set_mesh(arm, std::string(65, 'x')); });
    reject<std::invalid_argument>(doc, [&] { (void)doc.create("bad", unit, ObjectId{}); });
    reject<std::invalid_argument>(doc, [&] { doc.reparent(arm, ObjectId{99}, ReparentMode::keep_local); });
    const auto twice = scaling({2, 1, 1});
    doc.set_local(root, twice);
    const auto huge = scaling({std::numeric_limits<float>::max(), 1, 1});
    reject<std::overflow_error>(doc, [&] { (void)doc.create("bad", huge, root); });
    const auto pivot = doc.create("pivot", unit);
    (void)doc.create("end", huge, pivot);
    reject<std::overflow_error>(doc, [&] { doc.set_local(pivot, twice); });
    reject<std::overflow_error>(doc, [&] { doc.reparent(pivot, root, ReparentMode::keep_local); });
}

void fidelity()
{
    const std::string name = "Main Rail 01";
    write(input, "ArchetraScene 1 0009 1\r\n09 0 Unknown_9-x -0 2 -3 4 5 6 7 8 9 "
                 "3.4028235e38 1e-45 -12 " + name + "\r\n");
    auto doc = Document::load(input);
    const float expected[] = {-0.f, 2, -3, 4, 5, 6, 7, 8, 9, std::numeric_limits<float>::max(),
                              std::numeric_limits<float>::denorm_min(), -12};
    for (int pass = 0; pass < 2; ++pass) {
        const auto& object = doc.objects().front();
        require(object.name == name && object.mesh == "Unknown_9-x", "literal strings");
        for (unsigned i = 0; i < 12; ++i)
            require(std::bit_cast<std::uint32_t>(object.local(i / 4, i % 4)) ==
                    std::bit_cast<std::uint32_t>(expected[i]), "row order or float bits");
        doc.save(output);
        doc = Document::load(output);
    }
    const auto canonical = read(output);
    doc.save(input);
    require(canonical == read(input) && canonical.starts_with("ArchetraScene 1 9 1\n9 0 ") &&
            canonical.find('\r') == std::string::npos, "canonical rewrite");
}

void malformed()
{
    Document active;
    (void)active.create("preserved", translation({}));
    const std::string header = "ArchetraScene 1 2 1\n";
    const std::string fields = "1 0 0 0 0 1 0 0 0 0 1 0 ";
    const auto row = "1 0 - " + fields + "a\n";
    const auto bad = [&](const std::string& text, std::string_view field) {
        write(input, text);
        try {
            active = Document::load(input);
        } catch (const std::runtime_error& e) {
            const std::string_view reason = e.what();
            const auto* preserved = active.find({1});
            require(reason.find("input.scene") != reason.npos && reason.find(field) != reason.npos &&
                    preserved && preserved->name == "preserved", e.what());
            return;
        }
        throw std::runtime_error("accepted invalid file");
    };
    bad("", "line 1");
    bad("\xef\xbb\xbf" + header + row, "signature");
    bad("ArchetraScene 2 0 0\n", "version");
    bad("ArchetraScene 1 18446744073709551616 0\n", "last_id");
    bad("ArchetraScene 1 0 10001\n", "count");
    bad("ArchetraScene 1 0 1\n" + row, "id");
    bad("ArchetraScene 1 2 2\n" + row + row, "duplicate");
    bad(header, "line 2");
    bad(header + row + "\n", "trailing");
    bad(header + row.substr(0, row.size() - 1) + "\r", "expected LF after CR");
    bad(header + row.substr(0, row.size() - 1), "line 2");
    bad(header + "0 0 - " + fields + "a\n", "id");
    bad(header + "1 2 - " + fields + "a\n", "parent 2");
    bad("ArchetraScene 1 2 2\n1 2 - " + fields + "a\n2 1 - " + fields + "b\n", "hierarchy");
    bad(header + "1 0 9key " + fields + "a\n", "mesh");
    bad(header + "1 0 a! " + fields + "a\n", "invalid mesh character");
    for (auto token : {"1x", "1.", ".1", "+1", "nan", "-inf", "1e", "1e39", "1e-99"})
        bad(header + "1 0 - " + token + fields.substr(1) + "a\n", "coefficient");
    for (auto name : {"", "\xff", "\t"})
        bad(header + "1 0 - " + fields + name + "\n", "name");
}

void publication()
{
    Document doc;
    (void)doc.create("rail", translation({1, 2, 3}), {}, "cube");
    write(output, "old");
    write("output.scene.tmp.0", "unrelated");
    doc.save(output);
    const auto reloaded = Document::load(output);
    require(reloaded.objects().size() == 1 && reloaded.objects()[0].name == "rail" &&
            read("output.scene.tmp.0") == "unrelated", "replace or temporary collision");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "supply a scratch directory");
        fs::create_directories(argv[1]);
        fs::current_path(argv[1]);
        identity();
        edits();
        fidelity();
        malformed();
        publication();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
