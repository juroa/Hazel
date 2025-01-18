#include <archetra/scene/scene.hpp>

#include "validation.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <new>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace archetra::scene {
namespace {

namespace fs = std::filesystem;
using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;

std::string display(const fs::path& path)
{
    const auto utf8 = path.u8string();
    return {reinterpret_cast<const char*>(utf8.data()), utf8.size()};
}

File open_file(const fs::path& path, bool write)
{
    // Exclusive creation prevents a stale sibling from being truncated.
    std::FILE* file = nullptr;
#ifdef _WIN32
    const int error = _wfopen_s(&file, path.c_str(), write ? L"wbx" : L"rb");
#else
    file = std::fopen(path.c_str(), write ? "wbx" : "rb");
    const int error = errno;
#endif
    if (!file && !(write && error == EEXIST))
        throw fs::filesystem_error(write ? "create temporary" : "open for reading", path,
                                   std::error_code(error, std::generic_category()));
    return File(file, std::fclose);
}

void check_path(const fs::path& path)
{
    if (path.empty() || path.native().find(fs::path::value_type{}) != fs::path::string_type::npos)
        throw std::runtime_error("Invalid scene file path (empty or embedded null)");
}

int read_byte(std::FILE* file)
{
    const int c = std::fgetc(file);
    if (c == EOF && std::ferror(file))
        throw std::runtime_error("read failure");
    return c;
}

std::string read_line(std::FILE* file)
{
    std::string line;
    for (;;) {
        const int c = read_byte(file);
        if (c == '\n')
            return line;
        if (c == '\r') {
            if (read_byte(file) != '\n')
                throw std::runtime_error("expected LF after CR");
            return line;
        }
        if (c == EOF)
            throw std::runtime_error("unexpected EOF, expected a terminated line");
        if (line.size() == 1024)
            throw std::runtime_error("line exceeds 1024 bytes");
        line.push_back(static_cast<char>(c));
    }
}

// Consume exactly one separator. After the last coefficient the remainder is the name.
std::string_view take(std::string_view& line, const char* field)
{
    const auto end = line.find(' ');
    if (end == 0 || end == line.npos)
        throw std::runtime_error(std::string("expected ") + field + " followed by a space");
    const auto token = line.substr(0, end);
    line.remove_prefix(end + 1);
    return token;
}

std::uint64_t number(std::string_view token, const char* field)
{
    std::uint64_t value;
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, value);
    if (token.size() > 20 || result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error(std::string("invalid unsigned ") + field);
    return value;
}

float coefficient(std::string_view token, unsigned row, unsigned column)
{
    // General from_chars also accepts .5, 1. and special values. v1 does not.
    const auto mantissa = token.substr(0, token.find_first_of("eE"));
    const auto first = mantissa.starts_with('-') ? 1u : 0u;
    const auto end = token.data() + token.size();
    float value;
    const auto result = std::from_chars(token.data(), end, value);
    if (token.size() > 32 || first >= mantissa.size() || mantissa[first] == '.' ||
        mantissa.back() == '.' || result.ec != std::errc{} || result.ptr != end ||
        !std::isfinite(value))
        throw std::runtime_error("invalid local coefficient (" + std::to_string(row) + ", " +
                                 std::to_string(column) + ")");
    return value;
}

Object parse_object(std::string_view row, std::uint64_t last)
{
    Object object{};
    object.id.value = number(take(row, "id"), "id");
    if (!object.id.value || object.id.value > last)
        throw std::runtime_error("id outside [1, last_id]: " + std::to_string(object.id.value));
    if (const auto parent = number(take(row, "parent"), "parent")) {
        if (parent == object.id.value)
            throw std::runtime_error("self parent on id " + std::to_string(parent));
        object.parent = ObjectId{parent};
    }
    const auto mesh = take(row, "mesh");
    if (mesh != "-") {
        detail::check_mesh(mesh);
        object.mesh = mesh;
    }
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 4; ++j)
            object.local(i, j) = coefficient(take(row, "local coefficient"), i, j);
    object.local(3, 3) = 1;
    detail::check_name(row);
    object.name = row;
    return object;
}

std::string encode(std::span<const Object> objects, std::uint64_t last)
{
    std::string text = "ArchetraScene 1 " + std::to_string(last) + " " +
                       std::to_string(objects.size()) + "\n";
    for (const auto& object : objects) {
        text += std::to_string(object.id.value) + " ";
        text += object.parent ? std::to_string(object.parent->value) : "0";
        text += ' ';
        if (object.mesh)
            text += *object.mesh;
        else
            text += '-';
        for (unsigned i = 0; i < 3; ++i) {
            for (unsigned j = 0; j < 4; ++j) {
                char buffer[32];
                const auto result = std::to_chars(buffer, buffer + sizeof buffer, object.local(i, j));
                if (result.ec != std::errc{})
                    throw std::runtime_error("cannot encode local coefficient");
                text += ' ';
                text.append(buffer, result.ptr);
            }
        }
        text += ' ';
        text += object.name;
        text += '\n';
    }
    return text;
}

} // namespace

Document Document::load(const fs::path& path)
{
    check_path(path);
    auto file = open_file(path, false);
    Document doc;
    std::size_t line = 1;
    try {
        const auto header = read_line(file.get());
        std::string_view fields = header;
        if (take(fields, "signature") != "ArchetraScene")
            throw std::runtime_error("invalid signature");
        if (take(fields, "version") != "1")
            throw std::runtime_error("unsupported version");
        doc.last_id_ = number(take(fields, "last_id"), "last_id");
        const auto count = number(fields, "count");
        if (count > detail::max_objects)
            throw std::runtime_error("count exceeds 10000");

        // One ordered map handles duplicates, forward references and source locations.
        struct Row {
            Object object;
            std::size_t source;
        };
        std::map<ObjectId, Row> rows;
        for (line = 2; line <= count + 1; ++line) {
            auto object = parse_object(read_line(file.get()), doc.last_id_);
            const auto id = object.id;
            if (!rows.emplace(id, Row{std::move(object), line}).second)
                throw std::runtime_error("duplicate id " + std::to_string(id.value));
        }
        if (read_byte(file.get()) != EOF)
            throw std::runtime_error("trailing bytes after declared count");

        doc.objects_.reserve(rows.size());
        for (auto& [id, row] : rows) {
            const auto parent = row.object.parent;
            if (parent && !rows.contains(*parent)) {
                line = row.source;
                throw std::runtime_error("missing parent " + std::to_string(parent->value) +
                                         " for id " + std::to_string(id.value));
            }
            doc.objects_.push_back(std::move(row.object));
        }
        line = 0;
        (void)doc.world_transforms();
    } catch (const std::bad_alloc&) {
        throw;
    } catch (const std::exception& error) {
        const auto where = line ? "line " + std::to_string(line) : "hierarchy";
        throw std::runtime_error(display(path) + ": " + where + ": " + error.what());
    }
    return doc;
}

void Document::save(const fs::path& path) const
{
    check_path(path);
    // Prepare all bytes before creating a sibling. Nothing writes to the destination.
    const auto bytes = encode(objects_, last_id_);
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        auto temporary = path;
        temporary += ".tmp." + std::to_string(attempt);
        auto file = open_file(temporary, true);
        if (!file)
            continue;

        const auto count = std::fwrite(bytes.data(), 1, bytes.size(), file.get());
        const bool written = count == bytes.size() && !std::ferror(file.get());
        const bool closed = std::fclose(file.release()) == 0;
        std::error_code error;
        if (written && closed) {
            fs::rename(temporary, path, error);
            if (!error)
                return;
        }
        std::error_code cleanup;
        fs::remove(temporary, cleanup);
        const char* operation = !written ? "write" : !closed ? "close" : "rename";
        std::string message = display(path) + ": " + operation;
        if (error)
            message += ": " + error.message();
        if (cleanup)
            message += "; cleanup " + display(temporary) + ": " + cleanup.message();
        throw std::runtime_error(message);
    }
    throw std::runtime_error(display(path) + ": no free temporary name");
}

} // namespace archetra::scene
