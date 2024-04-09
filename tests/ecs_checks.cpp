#include <archetra/ecs/world.hpp>

#include "ecs_shared.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <vector>

using namespace archetra::ecs;

namespace {

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

struct X { int value; };
struct Y { int value; };
struct Tag {};
struct RiskyMove { RiskyMove(RiskyMove&&) noexcept(false); };
struct RiskyAssign {
    RiskyAssign(RiskyAssign&&) noexcept = default;
    RiskyAssign& operator=(RiskyAssign&&) noexcept(false);
};
struct RiskyDestructor { ~RiskyDestructor() noexcept(false); };

template<class T>
concept Storable = requires(World& w, Entity e) { w.emplace<T>(e); };
template<class... Ts>
concept Queryable = requires(World& w) { w.each<Ts...>([](Entity, auto&...) {}); };

static_assert(Storable<X> && !Storable<bool> && !Storable<const X> && !Storable<volatile X>);
static_assert(!Storable<X&> && !Storable<int[2]> && !Storable<void>);
static_assert(!Storable<RiskyMove> && !Storable<RiskyAssign> && !Storable<RiskyDestructor>);
static_assert(Queryable<X, const Y> && !Queryable<> && !Queryable<X, const X>);
static_assert(!Queryable<bool> && !Queryable<volatile X> && !Queryable<X&>);
static_assert(!std::is_move_constructible_v<World> && !std::is_copy_constructible_v<World>);
static_assert(std::same_as<decltype(std::declval<const World&>().try_get<X>({})), const X*>);

template<class Error>
void expect(auto operation)
{
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("missing exception");
}

void lifecycle()
{
    World w;
    const auto a = w.create();
    const auto b = w.create();
    require(w.alive(a) && !w.has<X>(a) && !w.remove<X>(a), "empty entity");
    w.destroy(a);
    const auto c = w.create();
    require(c.index == a.index && c.generation != a.generation, "reuse");
    w.emplace<X>(c, 15);
    for (Entity bad : {Entity{}, a, Entity{999, 1}}) {
        require(!w.alive(bad) && !w.has<X>(bad) && !w.try_get<X>(bad), "invalid read");
        expect<std::invalid_argument>([&] { w.destroy(bad); });
        expect<std::invalid_argument>([&] { w.emplace<X>(bad, 17); });
        expect<std::invalid_argument>([&] { w.remove<X>(bad); });
    }
    expect<std::logic_error>([&] { w.emplace<X>(c, 16); });
    require(w.try_get<X>(c)->value == 15 && w.alive(b), "invalid write changed state");
    insert_shared(w, c);
    int count = 0;
    w.each<SharedValue>([&](Entity e, SharedValue& s) {
        require(e == c && s.number == 42, "cross-TU query");
        ++count;
    });
    require(count == 1 && w.remove<SharedValue>(c), "cross-TU removal");
    require(!w.alive(a) && w.alive(b) && w.alive(c), "live state");
}

void migration()
{
    World w;
    const auto a = w.create();
    const auto b = w.create();
    w.emplace<X>(a, 1);
    w.emplace<Y>(a, 2);
    w.emplace<Y>(b, 4);
    // Exercise an argument borrowed from an existing column before migration.
    auto& copied = w.emplace<X>(b, w.try_get<X>(a)->value);
    require(copied.value == 1, "borrow across destination growth");
    copied.value = 3;
    require(w.try_get<X>(a) + 1 == w.try_get<X>(b) &&
            w.try_get<Y>(a) + 1 == w.try_get<Y>(b), "canonical contiguous columns");

    const auto check_pairs = [&] {
        require(w.try_get<X>(a)->value == 1 && w.try_get<Y>(a)->value == 2 &&
                w.try_get<X>(b)->value == 3 && w.try_get<Y>(b)->value == 4, "row correspondence");
    };
    for (int round = 0; round < 16; ++round) {
        w.emplace<Tag>(a);
        check_pairs();
        w.emplace<Tag>(b);
        check_pairs();
        require(w.remove<Tag>(a) && !w.has<Tag>(a), "remove tag a");
        check_pairs();
        require(w.remove<Tag>(b) && !w.has<Tag>(b), "remove tag b");
        check_pairs();
    }
    // Drop each key from the same triple independently of RTTI ordering.
    w.emplace<Tag>(a);
    require(w.remove<X>(a) && w.has<Tag>(a) && w.try_get<Y>(a)->value == 2, "drop X");
    w.emplace<X>(a, 1);
    require(w.remove<Y>(a) && w.has<Tag>(a) && w.try_get<X>(a)->value == 1, "drop Y");
    w.emplace<Y>(a, 2);
    check_pairs();
    w.remove<Tag>(a);
    check_pairs();
    w.destroy(a);
    require(w.try_get<Y>(b)->value == 4 && w.remove<X>(b) && w.remove<Y>(b), "dense deletion");
    require(!w.has<X>(b) && !w.has<Y>(b) && w.alive(b), "return to empty entity");
}

struct Tracked {
    static inline int made{}, destroyed{}, moves{}, assignments{}, resources{};
    struct Token {
        explicit Token(int n) : value(n) { ++resources; }
        ~Token() { --resources; }
        int value;
    };
    std::unique_ptr<Token> ptr;
    explicit Tracked(int n) : ptr(std::make_unique<Token>(n)) { ++made; }
    Tracked(Tracked&& other) noexcept : ptr(std::move(other.ptr)) { ++made; ++moves; }
    Tracked& operator=(Tracked&& other) noexcept
    {
        if (this == &other)
            std::terminate();
        ptr = std::move(other.ptr);
        ++assignments;
        return *this;
    }
    ~Tracked() { ++destroyed; }
};

struct alignas(64) AlignedBlock {
    int value;
    int padding[15]{};
};
struct Data { std::vector<int> values; };
struct Throws {
    explicit Throws(int) { throw std::runtime_error("construction failed"); }
};

void lifetimes()
{
    {
        World w;
        std::vector<Entity> ids;
        const auto check = [&](Entity e, int n) {
            const auto* block = w.try_get<AlignedBlock>(e);
            require(block && reinterpret_cast<std::uintptr_t>(block) % 64 == 0 &&
                    block->value == n, "aligned column");
            require(w.try_get<Tracked>(e)->ptr->value == n, "resource identity");
        };
        for (int i = 0; i < 64; ++i) {
            const auto e = w.create();
            ids.push_back(e);
            w.emplace<Tracked>(e, i);
            w.emplace<AlignedBlock>(e, i);
            check(e, i);
            w.emplace<Data>(e, std::vector<int>{i, i + 1});
            check(e, i);
        }
        for (int i = 0; i < 64; ++i) {
            const auto e = ids[i];
            check(e, i);
            require(w.try_get<Data>(e)->values.at(1) == i + 1, "vector contents");
            if (i % 2 == 0)
                w.remove<Data>(e);
            check(e, i);
        }
        expect<std::runtime_error>([&] { w.emplace<Throws>(ids[0], 1); });
        require(!w.has<Throws>(ids[0]) && Tracked::resources == 64, "throwing constructor");
        check(ids[0], 0);
        w.destroy(ids[0]);
        w.remove<Tracked>(ids[1]);
        require(Tracked::resources == 62 && Tracked::made - Tracked::destroyed == 62,
                "removal resource count");
    }
    require(Tracked::moves && Tracked::assignments && Tracked::made == Tracked::destroyed &&
            Tracked::resources == 0, "World destruction");
}

void queries()
{
    World w, other;
    const auto a = w.create();
    const auto b = w.create();
    const auto c = w.create();
    w.emplace<X>(a, 1);
    w.emplace<X>(b, 2);
    w.emplace<X>(c, 3);
    w.emplace<Y>(a, 10);
    w.emplace<Y>(b, 20);
    w.emplace<Tag>(b);
    w.emplace<Tag>(c);
    w.remove<Tag>(c); // Leave an empty X + Tag table.
    const auto& read = w;
    int count = 0;
    w.each<const Y, X>([&, token = std::make_unique<int>(1)](Entity e, const Y& y, X& x) {
        require(w.alive(e) && w.has<X>(e) && w.try_get<X>(e) == &x, "callback access");
        x.value += y.value * *token;
        ++count;
        expect<std::logic_error>([&] { (void)w.create(); });
        expect<std::logic_error>([&] { w.destroy(e); });
        expect<std::logic_error>([&] { w.emplace<Tag>(a); });
        expect<std::logic_error>([&] { w.remove<X>(e); });
        expect<std::logic_error>([&] { read.each<Tag>([](Entity, const Tag&) {}); });
        other.destroy(other.create());
    });
    require(count == 2 && read.try_get<X>(a)->value == 11 && read.try_get<X>(b)->value == 22 &&
            read.try_get<X>(c)->value == 3, "AND and superset query");
    read.each<Tag>([&](Entity e, auto& tag) {
        static_assert(std::same_as<decltype(tag), const Tag&>);
        require(e == b, "empty table visited");
        expect<std::logic_error>([&] { w.destroy(e); });
        expect<std::logic_error>([&] { w.each<X>([](Entity, X&) {}); });
    });
    int unmatched = 0;
    w.each<Data>([&](Entity, Data&) { ++unmatched; });
    require(unmatched == 0, "unexpected match");
    expect<std::logic_error>([&] { w.each<X>([&](Entity e, X&) { w.destroy(e); }); });
    expect<int>([&] {
        read.each<X>([&](Entity e, const X&) {
            if (e == a)
                throw 42;
        });
    });
    w.each<X>([](Entity, auto& x) { ++x.value; });
    require(w.remove<Tag>(b) && w.try_get<X>(c)->value == 4, "guard restoration");
}

} // namespace

int main()
{
    try {
        lifecycle();
        migration();
        lifetimes();
        queries();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
