// Tests for EvolutionTimeline (pokemon_rpg/domain/progression/EvolutionTimeline.h,
// E08): what the evolution animation shows at a time.
#include <doctest/doctest.h>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/progression/EvolutionTimeline.h"

namespace pokemon_rpg
{
namespace
{
    // How often the form changes from t = 0 to the end, sampled every `step` s.
    int formChanges(const EvolutionConfig &config, float step = 0.001f)
    {
        int changes = 0;
        bool evolved = EvolutionTimeline::at(config, 0.f).evolved;
        for (float t = 0.f; t <= EvolutionTimeline::duration(config) + step; t += step)
        {
            const bool now = EvolutionTimeline::at(config, t).evolved;
            if (now != evolved)
                ++changes;
            evolved = now;
        }
        return changes;
    }

    // A config whose times are exact in binary floats.
    EvolutionConfig exact()
    {
        EvolutionConfig config;
        config.fadeIn = 0.5f;
        config.swaps = 3;
        config.firstInterval = 0.5f;
        config.speedUp = 0.5f;
        config.hold = 0.5f;
        config.fadeOut = 0.5f;
        return config; // swaps 0.5, 0.25, 0.125: 2.375 s in all
    }
}

TEST_SUITE("EvolutionTimeline")
{
    TEST_CASE("the duration is the fades, the hold and every swap interval")
    {
        CHECK(EvolutionTimeline::duration(exact()) == 2.375f);
        const EvolutionConfig shipped; // 0.6 + 0.45 · (1 + 0.8 + 0.64 + 0.512 + 0.4096) + 0.5 + 0.6
        CHECK(EvolutionTimeline::duration(shipped) == doctest::Approx(3.21272f));
    }

    TEST_CASE("the phases: fade to white on the old form, swaps, hold and fade back on the new form")
    {
        const EvolutionConfig config = exact();
        using EvolutionTimeline::at;

        CHECK(at(config, -1.f).white == 0.f);
        CHECK(at(config, 0.f).white == 0.f);
        CHECK_FALSE(at(config, 0.f).evolved);
        CHECK(at(config, 0.25f).white == 0.5f); // halfway through the fade in
        CHECK_FALSE(at(config, 0.25f).evolved);

        // Three swaps, the last on the new form: new, old, new.
        CHECK(at(config, 0.5f).white == 1.f);
        CHECK(at(config, 0.5f).evolved);
        CHECK_FALSE(at(config, 1.f).evolved);
        CHECK(at(config, 1.25f).evolved);

        CHECK(at(config, 1.5f).white == 1.f); // hold
        CHECK(at(config, 1.5f).evolved);
        CHECK(at(config, 2.125f).white == 0.5f); // halfway through the fade out
        CHECK(at(config, 2.125f).evolved);
        CHECK_FALSE(at(config, 2.125f).done);

        const EvolutionTimeline::Frame end = at(config, 2.375f);
        CHECK(end.done);
        CHECK(end.white == 0.f);
        CHECK(end.evolved);
        CHECK(at(config, 10.f).done);
    }

    TEST_CASE("the form changes once per swap for an odd count, and the swaps end on the new form for any count")
    {
        const EvolutionConfig shipped; // 5 swaps
        CHECK(formChanges(shipped) == 5);

        for (int swaps : {1, 2, 4, 5})
        {
            CAPTURE(swaps);
            EvolutionConfig config = exact();
            config.swaps = swaps;
            const float lastSwap = EvolutionTimeline::duration(config) - config.hold - config.fadeOut - 0.01f;
            CHECK(EvolutionTimeline::at(config, lastSwap).evolved);
            CHECK(EvolutionTimeline::at(config, lastSwap).white == 1.f);
        }
    }
}

} // namespace pokemon_rpg
