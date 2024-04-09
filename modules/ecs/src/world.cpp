#include <archetra/ecs/world.hpp>

#include <algorithm>
#include <cassert>

namespace archetra::ecs {

World::World()
{
    tables_.push_back(std::make_unique<Archetype>());
}

Entity World::create()
{
    require_idle();
    auto& empty = *tables_.front();
    const bool reuse = first_free_ != no_slot;
    const auto index = reuse ? first_free_ : slots_.size();

    detail::reserve_one(empty.entities);
    if (!reuse)
        slots_.emplace_back();

    auto& slot = slots_[index];
    if (reuse)
        first_free_ = slot.row;
    const Entity entity{static_cast<std::uint32_t>(index), slot.generation};
    slot.table = &empty;
    slot.row = empty.entities.size();
    empty.entities.push_back(entity);
    return entity;
}

bool World::alive(Entity entity) const noexcept
{
    if (entity.index >= slots_.size())
        return false;
    const auto& slot = slots_[entity.index];
    return slot.table && slot.generation == entity.generation;
}

void World::require_idle() const
{
    if (iterating_)
        throw std::logic_error("Structural changes and nested queries are forbidden during each");
}

World::Slot& World::structural_slot(Entity entity)
{
    require_idle();
    if (!alive(entity))
        throw std::invalid_argument("Invalid entity");
    return slots_[entity.index];
}

void World::destroy(Entity entity)
{
    auto& slot = structural_slot(entity);
    erase_row(*slot.table, slot.row);
    slot.table = nullptr;
    ++slot.generation;
    slot.row = first_free_;
    first_free_ = entity.index;
}

World::ColumnBase* World::Archetype::find(std::type_index type) const noexcept
{
    const auto it = std::lower_bound(signature.begin(), signature.end(), type);
    if (it == signature.end() || *it != type)
        return nullptr;
    return columns[static_cast<std::size_t>(it - signature.begin())].get();
}

bool World::remove_type(Entity entity, std::type_index type)
{
    auto& slot = structural_slot(entity);
    if (!slot.table->find(type))
        return false;
    auto& target = prepare(*slot.table, type, nullptr);
    migrate(slot, target);
    return true;
}

World::Archetype& World::prepare(const Archetype& source, std::type_index type, Factory add)
{
    auto signature = source.signature;
    const auto it = std::lower_bound(signature.begin(), signature.end(), type);
    if (add)
        signature.insert(it, type);
    else
        signature.erase(it);

    Archetype* target = nullptr;
    for (const auto& table : tables_) {
        if (table->signature == signature) {
            target = table.get();
            break;
        }
    }
    if (!target) {
        auto table = std::make_unique<Archetype>();
        table->signature = std::move(signature);
        table->columns.reserve(table->signature.size());
        for (const auto key : table->signature) {
            table->columns.push_back(key == type ? add() : source.find(key)->empty_copy());
        }
        target = table.get();
        tables_.push_back(std::move(table));
    }

    detail::reserve_one(target->entities);
    for (auto& column : target->columns)
        column->prepare_append();
    return *target;
}

void World::migrate(Slot& slot, Archetype& target) noexcept
{
    auto& source = *slot.table;
    const auto row = slot.row;
    for (std::size_t i = 0; i < source.signature.size(); ++i) {
        if (auto* column = target.find(source.signature[i]))
            column->append_from(*source.columns[i], row);
    }
    target.entities.push_back(source.entities[row]);
    erase_row(source, row);
    slot.table = &target;
    slot.row = target.entities.size() - 1;
}

void World::erase_row(Archetype& table, std::size_t row) noexcept
{
    for (auto& column : table.columns) {
        assert(column->size() == table.entities.size());
        column->erase(row);
    }
    if (row != table.entities.size() - 1) {
        const auto displaced = table.entities.back();
        table.entities[row] = displaced;
        slots_[displaced.index].row = row;
    }
    table.entities.pop_back();
}

} // namespace archetra::ecs
