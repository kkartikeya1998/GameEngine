// Iteration benchmark for S28 (PLAN.md "Done when", DECISIONS.md D38).
// Not a test and not registered with ctest: run it by hand, in Release:
//   build-release/tests/ecs_benchmark.exe
//
// 10k entities, each with three components, iterated with each<A, B, C>.
// "before" is the pre-S28 pool (unordered_map, kept here as MapPool) driven by
// the same algorithm Registry::each uses: walk the smallest pool, look the
// other two up. "after" is Registry::each over the sparse-set pools.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <unordered_map>
#include <vector>

#include "engine/ecs/Registry.h"

namespace engine
{
namespace
{
    struct A
    {
        float x = 0.f;
        float y = 0.f;
    };
    struct B
    {
        float dx = 1.f;
        float dy = 2.f;
    };
    struct C
    {
        float k = 0.5f;
    };

    // The pre-S28 ComponentPool<T> (d2fba59), reduced to what each needs.
    template <typename T>
    class MapPool
    {
    public:
        void add(EntityID id) { data_.insert_or_assign(id, T{}); }
        T *get(EntityID id)
        {
            auto it = data_.find(id);
            return it == data_.end() ? nullptr : &it->second;
        }
        template <typename Fn>
        void forEachId(Fn &&fn) const
        {
            for (const auto &entry : data_)
                fn(entry.first);
        }
        std::size_t size() const { return data_.size(); }

    private:
        std::unordered_map<EntityID, T, EntityIDHash> data_;
    };

    constexpr int kEntities = 10000;
    constexpr int kWarmup = 200;
    constexpr int kRuns = 2000;

    inline void step(A &a, const B &b, const C &c)
    {
        a.x += b.dx * c.k;
        a.y += b.dy * c.k;
    }

    template <typename Body>
    double nsPerPass(Body &&body)
    {
        for (int i = 0; i < kWarmup; ++i)
            body();
        std::vector<double> samples;
        samples.reserve(kRuns);
        for (int i = 0; i < kRuns; ++i)
        {
            const auto start = std::chrono::steady_clock::now();
            body();
            const auto end = std::chrono::steady_clock::now();
            samples.push_back(std::chrono::duration<double, std::nano>(end - start).count());
        }
        std::nth_element(samples.begin(), samples.begin() + kRuns / 2, samples.end());
        return samples[kRuns / 2]; // median
    }

    // Churn: destroy every third entity and create as many again, so slots are
    // reused and the dense arrays are no longer in creation order.
    template <typename World>
    void populate(World &world, Registry &ids)
    {
        std::vector<EntityID> created;
        for (int i = 0; i < kEntities; ++i)
            created.push_back(ids.create());
        for (std::size_t i = 0; i < created.size(); i += 3)
            ids.destroy(created[i]);
        for (std::size_t i = 0; i < created.size(); i += 3)
            created[i] = ids.create();
        for (EntityID id : created)
            world.add(id);
    }

    struct OldWorld
    {
        MapPool<A> a;
        MapPool<B> b;
        MapPool<C> c;
        void add(EntityID id)
        {
            a.add(id);
            b.add(id);
            c.add(id);
        }
    };

    struct NewWorld
    {
        Registry &registry;
        void add(EntityID id)
        {
            registry.add<A>(id);
            registry.add<B>(id);
            registry.add<C>(id);
        }
    };
}

int run()
{
    Registry oldIds; // only hands out ids for the map pools
    OldWorld before;
    populate(before, oldIds);

    Registry registry;
    NewWorld after{registry};
    populate(after, registry);

    float checksum = 0.f;
    const double beforeNs = nsPerPass([&]
    {
        before.a.forEachId([&](EntityID id)
        {
            A *a = before.a.get(id);
            B *b = before.b.get(id);
            C *c = before.c.get(id);
            if (a && b && c)
                step(*a, *b, *c);
        });
    });
    const double afterNs = nsPerPass([&]
    {
        registry.each<A, B, C>([](EntityID, A &a, const B &b, const C &c) { step(a, b, c); });
    });

    before.a.forEachId([&](EntityID id) { checksum += before.a.get(id)->x; });
    registry.each<A>([&](EntityID, const A &a) { checksum += a.x; });

    std::printf("each<A, B, C> over %d entities (median of %d passes)\n", kEntities, kRuns);
    std::printf("  before (unordered_map pools): %10.0f ns/pass  %6.2f ns/entity\n", beforeNs, beforeNs / kEntities);
    std::printf("  after  (sparse-set pools):    %10.0f ns/pass  %6.2f ns/entity\n", afterNs, afterNs / kEntities);
    std::printf("  speed-up: %.2fx  (checksum %g)\n", beforeNs / afterNs, static_cast<double>(checksum));
    return 0;
}

} // namespace engine

int main()
{
    return engine::run();
}
