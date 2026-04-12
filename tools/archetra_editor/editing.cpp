#include "editing.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace editor {
namespace fs = std::filesystem;

std::vector<Row> hierarchy(const scene::Document& doc)
{
    const auto objects = doc.objects();
    std::vector<std::vector<std::size_t>> children(objects.size());
    std::vector<Row> stack, rows;
    for (std::size_t i = objects.size(); i-- > 0;) {
        if (auto parent = objects[i].parent)
            children[doc.find(*parent) - objects.data()].push_back(i);
        else
            stack.push_back({i, 0});
    }
    while (!stack.empty()) {
        const auto row = stack.back();
        stack.pop_back();
        rows.push_back(row);
        for (auto index : children[row.index])
            stack.push_back({index, row.depth + 1});
    }
    return rows;
}

std::string utf8(const fs::path& path)
{
    const auto bytes = path.u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

int pixel_edge(float edge, float logical_size, int pixels)
{
    if (logical_size <= 0 || pixels <= 0)
        return 0;
    return int(std::round(std::clamp(double(edge) / logical_size, 0.0, 1.0) * pixels));
}

namespace {

std::string decimal(float value)
{
    char text[48];
    const auto result = std::to_chars(text, text + sizeof text, value);
    return {text, result.ptr};
}

float number(const std::string& text)
{
    float value{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value))
        throw std::invalid_argument("Enter a finite number in every field.");
    return value;
}

} // namespace

math::Mat4 edited_local(const math::Mat4& original, const Transform& edit)
{
    auto result = edit.reset_basis ? math::translation({}) : original;
    for (int i = 0; i < 3; ++i)
        result(i, 3) = number(edit.position[i]);

    // Scale each column, then rotate its row pairs. Round only the final coefficients.
    double radians[3];
    for (int i = 0; i < 3; ++i)
        radians[i] = std::remainder(double(number(edit.degrees[i])), 360.0) * (std::numbers::pi / 180);
    for (int column = 0; column < 3; ++column) {
        const double factor = number(edit.factors[column]);
        double v[] = {result(0,column), result(1,column), result(2,column)};
        if (factor != 1)
            for (auto& coefficient : v)
                coefficient *= factor;
        for (int axis = 0; axis < 3; ++axis) {
            if (radians[axis] == 0)
                continue;
            const double c = std::cos(radians[axis]), s = std::sin(radians[axis]);
            const int a = (axis + 1) % 3, b = (axis + 2) % 3;
            const double x = v[a], y = v[b];
            v[a] = c * x - s * y;
            v[b] = s * x + c * y;
        }
        for (int row = 0; row < 3; ++row) {
            if (std::abs(v[row]) > std::numeric_limits<float>::max())
                throw std::overflow_error("Local basis exceeds the float range.");
            result(row, column) = float(v[row]);
        }
    }
    return result;
}

void Editor::begin(Edit edit)
{
    if (draft.edit != Edit::none)
        return;
    error.clear();
    if (edit == Edit::save && path.empty())
        edit = Edit::save_as;
    draft.edit = edit;
    if (edit == Edit::open || edit == Edit::save || edit == Edit::save_as) {
        draft.text = utf8(path);
    } else if (edit == Edit::root || edit == Edit::child) {
        draft.text = "Object";
    } else if (edit == Edit::close) {
        draft.confirm = dirty;
    } else if (selection) {
        if (edit == Edit::rename)
            draft.text = document.find(*selection)->name;
        else if (edit == Edit::mesh)
            draft.text = document.find(*selection)->mesh.value_or("");
        else if (edit == Edit::parent)
            draft.parent = document.find(*selection)->parent;
        else if (edit == Edit::transform) {
            const auto& local = document.find(*selection)->local;
            for (int i = 0; i < 3; ++i)
                draft.transform.position[i] = decimal(local(i, 3));
        }
    }
}

void Editor::cancel()
{
    draft = {};
    error.clear();
}

bool Editor::apply_file(bool confirmed)
{
    const auto& text = draft.text;
    if (text.empty())
        throw std::invalid_argument("A file path is required.");
    auto destination = draft.edit == Edit::save ? path : fs::path(std::u8string(text.begin(), text.end()));
    if (!confirmed) {
        draft.confirm = (draft.edit == Edit::open && dirty) ||
                        (draft.edit == Edit::save_as && fs::exists(destination));
        if (draft.confirm)
            return false;
    }

    if (draft.edit == Edit::open) {
        document = scene::Document::load(destination);
        selection.reset();
        ++generation;
        reset_sidebar = reset_parents = true;
    } else {
        document.save(destination);
    }
    path.swap(destination);
    dirty = false;
    return true;
}

bool Editor::apply_object()
{
    bool changed = true;
    switch (draft.edit) {
    case Edit::root:
    case Edit::child:
        selection = document.create(draft.text, math::translation({}),
            draft.edit == Edit::child ? selection : Parent{},
            draft.cube ? std::optional<std::string>("cube") : std::nullopt);
        break;
    case Edit::rename:
        changed = document.find(*selection)->name != draft.text;
        document.rename(*selection, draft.text);
        break;
    case Edit::mesh:
        changed = document.find(*selection)->mesh.value_or("") != draft.text;
        document.set_mesh(*selection, draft.text.empty() ? std::nullopt :
                          std::optional<std::string>(draft.text));
        break;
    case Edit::transform: {
        const auto local = document.find(*selection)->local;
        const auto result = edited_local(local, draft.transform);
        changed = result.elements != local.elements;
        if (changed)
            document.set_local(*selection, result);
        break;
    }
    case Edit::parent:
        changed = document.find(*selection)->parent != draft.parent;
        document.reparent(*selection, draft.parent, draft.keep_world ?
            spatial::ReparentMode::keep_world : spatial::ReparentMode::keep_local);
        break;
    case Edit::erase:
        document.erase_leaf(*selection);
        selection.reset();
        break;
    default:
        return false;
    }
    dirty |= changed;
    return true;
}

bool Editor::apply()
{
    const bool confirmed = std::exchange(draft.confirm, false);
    error.clear();
    try {
        switch (draft.edit) {
        case Edit::open:
        case Edit::save:
        case Edit::save_as:
            if (!apply_file(confirmed))
                return false;
            break;
        case Edit::close:
            done = true;
            break;
        default:
            if (!apply_object())
                return false;
        }
        cancel();
        return true;
    } catch (const std::exception& failure) {
        error = failure.what();
        return false;
    }
}

} // namespace editor
