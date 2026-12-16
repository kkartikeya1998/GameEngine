#include "pokemon_rpg/domain/progression/EvolutionTimeline.h"

#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
float EvolutionTimeline::duration(const EvolutionConfig &config)
{
    float total = config.fadeIn + config.hold + config.fadeOut;
    float interval = config.firstInterval;
    for (int i = 0; i < config.swaps; ++i)
    {
        total += interval;
        interval *= config.speedUp;
    }
    return total;
}

EvolutionTimeline::Frame EvolutionTimeline::at(const EvolutionConfig &config, float t)
{
    if (t < 0.f)
        t = 0.f;
    if (t < config.fadeIn)
        return Frame{t / config.fadeIn, false, false};
    t -= config.fadeIn;

    float interval = config.firstInterval;
    for (int i = 0; i < config.swaps; ++i)
    {
        if (t < interval)
            return Frame{1.f, (config.swaps - 1 - i) % 2 == 0, false};
        t -= interval;
        interval *= config.speedUp;
    }

    if (t < config.hold)
        return Frame{1.f, true, false};
    t -= config.hold;
    if (t < config.fadeOut)
        return Frame{1.f - t / config.fadeOut, true, false};
    return Frame{0.f, true, true};
}

} // namespace pokemon_rpg
