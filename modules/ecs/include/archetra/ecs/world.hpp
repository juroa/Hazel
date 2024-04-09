#pragma once

#include <archetra/ecs/entity.hpp>

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <vector>

#if !defined(__cpp_rtti) && !defined(_CPPRTTI)
#error "Archetra ECS requires RTTI"
#endif

namespace archetra::ecs {
namespace detail {

template<class T>
concept Component = std::is_object_v<T> && !std::is_array_v<T> &&
    std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
    requires { sizeof(T); } && std::is_nothrow_move_constructible_v<T> &&
    std::is_nothrow_move_assignable_v<T> && std::is_nothrow_destructible_v<T>;

template<class T, class... Rest>
consteval bool unique_types()
{
    if constexpr (sizeof...(Rest) == 0)
        return true;
    else
        return (!std::same_as<T, Rest> && ...) && unique_types<Rest...>();
}

template<class... Ts>
concept Query = sizeof...(Ts) > 0 && (Component<std::remove_const_t<Ts>> && ...) &&
    unique_types<std::remove_const_t<Ts>...>();

template<class T>
void reserve_one(std::vector<T>& values)
{
    if (values.size() == values.capacity())
        values.reserve(values.empty() ? 4 : values.capacity() * 2);
}

} // namespace detail

// Single-threaded archetype storage. Reacquire component pointers/references after structural calls.
class World {
public:
    World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    World(World&&) = delete;
    World& operator=(World&&) = delete;

    [[nodiscard]] Entity create();
    void destroy(Entity entity);
    [[nodiscard]] bool alive(Entity entity) const noexcept;

    template<detail::Component T, class... Args>
    T& emplace(Entity entity, Args&&... args)
    {
        auto& slot = structural_slot(entity);
        if (slot.table->find(typeid(T)))
            throw std::logic_error("Component already present");

        // Construct before destination reserve in case args borrow from an existing column.
        T value(std::forward<Args>(args)...);
        auto& target = prepare(*slot.table, typeid(T), []() -> std::unique_ptr<ColumnBase> {
            return std::make_unique<Column<T>>();
        });
        auto& added = target.column<T>()->values.emplace_back(std::move(value));
        migrate(slot, target);
        return added;
    }

    template<detail::Component T>
    bool remove(Entity entity)
    {
        return remove_type(entity, typeid(T));
    }

    template<detail::Component T>
    [[nodiscard]] bool has(Entity entity) const noexcept
    {
        return alive(entity) && slots_[entity.index].table->find(typeid(T));
    }

    template<detail::Component T>
    [[nodiscard]] T* try_get(Entity entity) noexcept
    {
        return const_cast<T*>(std::as_const(*this).try_get<T>(entity));
    }

    template<detail::Component T>
    [[nodiscard]] const T* try_get(Entity entity) const noexcept
    {
        if (!alive(entity))
            return nullptr;
        const auto& slot = slots_[entity.index];
        const auto* column = slot.table->column<T>();
        return column ? std::addressof(column->values[slot.row]) : nullptr;
    }

    // In-place value edits are fine; defer structural changes until each() returns.
    template<class... Ts, class F>
        requires detail::Query<Ts...>
    void each(F&& callback)
    {
        visit<Ts...>(callback);
    }

    template<class... Ts, class F>
        requires detail::Query<Ts...>
    void each(F&& callback) const
    {
        visit<const Ts...>(callback);
    }

private:
    struct ColumnBase {
        virtual ~ColumnBase() = default;
        virtual std::unique_ptr<ColumnBase> empty_copy() const = 0;
        virtual std::size_t size() const noexcept = 0;
        virtual void prepare_append() = 0;
        virtual void append_from(ColumnBase& source, std::size_t row) noexcept = 0;
        virtual void erase(std::size_t row) noexcept = 0;
    };

    template<class T>
    struct Column final : ColumnBase {
        std::vector<T> values;

        std::unique_ptr<ColumnBase> empty_copy() const override
        {
            return std::make_unique<Column<T>>();
        }
        std::size_t size() const noexcept override { return values.size(); }
        void prepare_append() override { detail::reserve_one(values); }

        void append_from(ColumnBase& source, std::size_t row) noexcept override
        {
            auto& other = static_cast<Column<T>&>(source);
            values.emplace_back(std::move(other.values[row]));
        }

        void erase(std::size_t row) noexcept override
        {
            if (row != values.size() - 1)
                values[row] = std::move(values.back());
            values.pop_back();
        }
    };

    struct Archetype {
        std::vector<std::type_index> signature;
        std::vector<std::unique_ptr<ColumnBase>> columns;
        std::vector<Entity> entities;

        ColumnBase* find(std::type_index type) const noexcept;

        template<class T>
        Column<std::remove_const_t<T>>* column() const noexcept
        {
            return static_cast<Column<std::remove_const_t<T>>*>(find(typeid(T)));
        }
    };

    struct Slot {
        std::uint32_t generation = 1;
        Archetype* table = nullptr;
        std::size_t row = 0;
    };

    static constexpr std::size_t no_slot = static_cast<std::size_t>(-1);
    std::size_t first_free_ = no_slot;
    std::vector<Slot> slots_;
    std::vector<std::unique_ptr<Archetype>> tables_;
    mutable bool iterating_ = false;

    void require_idle() const;
    Slot& structural_slot(Entity entity);
    bool remove_type(Entity entity, std::type_index type);
    using Factory = std::unique_ptr<ColumnBase> (*)();
    Archetype& prepare(const Archetype& source, std::type_index type, Factory add);
    void migrate(Slot& slot, Archetype& target) noexcept;
    void erase_row(Archetype& table, std::size_t row) noexcept;

    template<class... Ts, class F>
    void visit(F& callback) const
    {
        static_assert(std::invocable<F&, Entity, Ts&...>,
                      "Expected a callback taking Entity and the requested component references");
        require_idle();
        iterating_ = true;
        struct Guard {
            bool& active;
            ~Guard() { active = false; }
        } guard{iterating_};

        for (const auto& table : tables_) {
            if (table->entities.empty())
                continue;
            const auto rows = [&](auto*... columns) {
                if ((columns && ...)) {
                    for (std::size_t i = 0; i < table->entities.size(); ++i)
                        std::invoke(callback, Entity(table->entities[i]),
                                    static_cast<Ts&>(columns->values[i])...);
                }
            };
            rows(table->column<Ts>()...);
        }
    }
};

} // namespace archetra::ecs
