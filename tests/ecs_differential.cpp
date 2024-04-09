#include <archetra/ecs/world.hpp>

#include <algorithm>
#include <array>
#include <iostream>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

using namespace archetra::ecs;

namespace {

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

// Flat reference table tracking live handles and their optional components.
struct Record {
    Entity entity;
    std::array<std::optional<int>, 3> values{};
};

template<int I>
struct Field { int value; };

template<int I>
void compare(const World& world, const Record& ref)
{
    const auto& value = ref.values[I];
    const auto* actual = world.try_get<Field<I>>(ref.entity);
    require(world.has<Field<I>>(ref.entity) == value.has_value(), "membership");
    require(value ? actual && actual->value == *value : !actual, "value mismatch");
}

void compare_all(const World& world, const std::vector<Record>& live)
{
    std::size_t expected_f0 = 0;
    for (const auto& ref : live) {
        require(world.alive(ref.entity), "missing handle");
        compare<0>(world, ref);
        compare<1>(world, ref);
        compare<2>(world, ref);
        if (ref.values[0])
            ++expected_f0;
    }

    std::size_t seen_f0 = 0;
    world.each<Field<0>>([&](Entity e, const auto&) {
        require(world.alive(e), "visited dead entity");
        ++seen_f0;
    });
    require(seen_f0 == expected_f0, "component column count");

    std::vector<Entity> expected;
    for (const auto& ref : live)
        if (ref.values[0] && ref.values[2])
            expected.push_back(ref.entity);
    world.each<Field<2>, Field<0>>([&](Entity e, const auto&, const auto&) {
        const auto it = std::find(expected.begin(), expected.end(), e);
        require(it != expected.end(), "duplicate or unexpected match");
        expected.erase(it);
    });
    require(expected.empty(), "missing match");
}

template<int I>
void change(World& world, Record& ref, unsigned op, int n)
{
    auto& value = ref.values[I];
    const auto e = ref.entity;
    if (op == 2 || op == 3) {
        if (!value) {
            world.emplace<Field<I>>(e, n);
            value = n;
        } else {
            try {
                world.emplace<Field<I>>(e, n);
                throw std::runtime_error("accepted duplicate");
            } catch (const std::logic_error&) {
            }
        }
    } else if (op == 4) {
        require(world.remove<Field<I>>(e) == value.has_value(), "remove result");
        value.reset();
    } else if (op == 5 && value) {
        world.try_get<Field<I>>(e)->value = n;
        value = n;
    }
    compare<I>(world, ref);
}

void run(unsigned seed)
{
    World world;
    std::vector<Record> live;
    std::vector<Entity> stale{Entity{}};
    std::mt19937 next(seed);
    constexpr int steps = 4000;
    int reused = 0;
    for (int i = 0; i < steps; ++i) {
        const unsigned op = next() % 10;
        if (live.empty() || ((op == 0 || op == 9) && live.size() < 96)) {
            const auto e = world.create();
            for (const auto& ref : live)
                require(ref.entity.index != e.index, "reused live index");
            require(std::find(stale.begin(), stale.end(), e) == stale.end(), "reissued handle");
            if (e.generation > 1)
                ++reused;
            live.push_back({e});
        } else {
            auto& ref = live[next() % live.size()];
            if (op == 1) {
                world.destroy(ref.entity);
                stale.push_back(ref.entity);
                ref = live.back();
                live.pop_back();
            } else if (op == 7) {
                world.each<const Field<1>, Field<0>>([](Entity, const auto& y, auto& x) {
                    x.value += y.value;
                });
                for (auto& record : live)
                    if (record.values[1] && record.values[0])
                        *record.values[0] += *record.values[1];
            } else if (op == 8) {
                const auto e = stale[next() % stale.size()];
                require(!world.alive(e) && !world.has<Field<0>>(e) && !world.try_get<Field<1>>(e),
                        "stale read");
                try {
                    world.remove<Field<2>>(e);
                    throw std::runtime_error("stale write");
                } catch (const std::invalid_argument&) {
                }
            } else {
                const int n = static_cast<int>(next() % 1000);
                switch (next() % 3) {
                case 0: change<0>(world, ref, op, n); break;
                case 1: change<1>(world, ref, op, n); break;
                case 2: change<2>(world, ref, op, n); break;
                }
            }
        }
        if (i % 32 == 0 || op == 7)
            compare_all(world, live);
    }
    compare_all(world, live);
    for (auto e : stale)
        require(!world.alive(e), "resurrected stale handle");
    require(reused > 0, "no slot reuse");
    std::cout << "seed " << seed << ", " << steps << " operations, " << reused << " reuses\n";
}

} // namespace

int main()
{
    try {
        for (unsigned seed : {7u, 42u, 1024u})
            run(seed);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
