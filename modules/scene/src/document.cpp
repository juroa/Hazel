#include <archetra/scene/scene.hpp>

#include "validation.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace archetra::scene {

void detail::check_name(std::string_view name)
{
    if (name.empty() || name.size() > 255)
        throw std::invalid_argument("name requires 1 to 255 bytes");

    // Decode one scalar at a time. The minimum rules out overlong encodings.
    while (!name.empty()) {
        const unsigned char lead = name.front();
        name.remove_prefix(1);
        unsigned count, scalar, minimum;
        if (lead < 0x80) {
            count = 0; scalar = lead; minimum = 0;
        } else if ((lead & 0xe0) == 0xc0) {
            count = 1; scalar = lead & 31; minimum = 0x80;
        } else if ((lead & 0xf0) == 0xe0) {
            count = 2; scalar = lead & 15; minimum = 0x800;
        } else if ((lead & 0xf8) == 0xf0) {
            count = 3; scalar = lead & 7; minimum = 0x10000;
        } else {
            throw std::invalid_argument("invalid UTF-8 name lead byte");
        }
        for (unsigned i = 0; i < count; ++i) {
            if (name.empty() || (name.front() & 0xc0) != 0x80)
                throw std::invalid_argument("invalid UTF-8 name continuation");
            scalar = (scalar << 6) | (name.front() & 63);
            name.remove_prefix(1);
        }
        if (scalar < minimum || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
            throw std::invalid_argument("invalid UTF-8 name encoding");
        if (scalar < 32 || (scalar >= 0x7f && scalar <= 0x9f))
            throw std::invalid_argument("control character in name");
    }
}

void detail::check_mesh(std::string_view key)
{
    const auto letter = [](char c) { return ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z'); };
    if (key.empty() || key.size() > 64 || !letter(key.front()))
        throw std::invalid_argument("mesh needs an initial letter and 1 to 64 bytes");
    for (char c : key.substr(1))
        if (!letter(c) && !(c >= '0' && c <= '9') && c != '_' && c != '-')
            throw std::invalid_argument("invalid mesh character");
}

std::span<const Object> Document::objects() const noexcept
{
    return objects_;
}

const Object* Document::find(ObjectId id) const noexcept
{
    const auto it = std::ranges::lower_bound(objects_, id, {}, &Object::id);
    return it != objects_.end() && it->id == id ? &*it : nullptr;
}

namespace {

std::size_t index_of(const Document& doc, ObjectId id)
{
    const auto* object = doc.find(id);
    if (!object)
        throw std::invalid_argument("Missing object ID " + std::to_string(id.value));
    return static_cast<std::size_t>(object - doc.objects().data());
}

std::size_t parent_index(const Document& doc, std::optional<ObjectId> parent)
{
    return parent ? index_of(doc, *parent) : spatial::no_parent;
}

std::vector<spatial::Node> extract(const Document& doc)
{
    std::vector<spatial::Node> nodes;
    nodes.reserve(doc.objects().size() + 1);
    for (const auto& object : doc.objects())
        nodes.push_back({parent_index(doc, object.parent), object.local});
    return nodes;
}

} // namespace

std::vector<math::Mat4> Document::world_transforms() const
{
    return spatial::compute_world_transforms(extract(*this));
}

ObjectId Document::create(std::string name, math::Mat4 local, std::optional<ObjectId> parent,
                          std::optional<std::string> mesh)
{
    detail::check_name(name);
    if (mesh)
        detail::check_mesh(*mesh);
    const auto destination = parent_index(*this, parent);
    if (objects_.size() == detail::max_objects)
        throw std::length_error("Scene object limit reached");
    if (last_id_ == std::numeric_limits<std::uint64_t>::max())
        throw std::overflow_error("Scene ID space exhausted");

    auto nodes = extract(*this);
    nodes.push_back({destination, local});
    (void)spatial::compute_world_transforms(nodes);
    const ObjectId id{last_id_ + 1};
    objects_.push_back({id, std::move(name), parent, local, std::move(mesh)});
    last_id_ = id.value;
    return id;
}

void Document::rename(ObjectId id, std::string name)
{
    detail::check_name(name);
    objects_[index_of(*this, id)].name = std::move(name);
}

void Document::set_mesh(ObjectId id, std::optional<std::string> mesh)
{
    if (mesh)
        detail::check_mesh(*mesh);
    objects_[index_of(*this, id)].mesh = std::move(mesh);
}

void Document::set_local(ObjectId id, math::Mat4 local)
{
    const auto i = index_of(*this, id);
    auto nodes = extract(*this);
    nodes[i].local = local;
    (void)spatial::compute_world_transforms(nodes);
    objects_[i].local = local;
}

void Document::reparent(ObjectId id, std::optional<ObjectId> parent, spatial::ReparentMode mode)
{
    const auto i = index_of(*this, id);
    const auto destination = parent_index(*this, parent);
    auto nodes = extract(*this);
    nodes[i] = spatial::reparented_node(nodes, i, destination, mode);
    // A valid proposal for the moved node can still overflow a descendant.
    (void)spatial::compute_world_transforms(nodes);
    objects_[i].parent = parent;
    objects_[i].local = nodes[i].local;
}

void Document::erase_leaf(ObjectId id)
{
    const auto i = index_of(*this, id);
    for (const auto& object : objects_)
        if (object.parent == id)
            throw std::logic_error("Cannot erase an object with children");
    objects_.erase(objects_.begin() + i);
}

} // namespace archetra::scene
