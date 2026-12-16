#include "pokemon_rpg/state/EvolutionAnimation.h"

#include "pokemon_rpg/domain/progression/EvolutionTimeline.h"

namespace pokemon_rpg
{
void EvolutionAnimation::start()
{
    driver_.showForm(false);
    shownEvolved_ = false;
    white(0.f);
}

void EvolutionAnimation::white(float value)
{
    white_ = value;
    driver_.setWhite(value);
}

void EvolutionAnimation::update(float dt)
{
    if (finished_)
        return;

    if (cancelling_)
    {
        cancelT_ += dt;
        if (cancelT_ >= config_.fadeOut)
        {
            white(0.f);
            driver_.cancel();
            finished_ = true;
            return;
        }
        white(cancelFrom_ * (1.f - cancelT_ / config_.fadeOut));
        return;
    }

    t_ += dt;
    const EvolutionTimeline::Frame frame = EvolutionTimeline::at(config_, t_);
    if (frame.evolved != shownEvolved_)
    {
        driver_.showForm(frame.evolved);
        shownEvolved_ = frame.evolved;
    }
    white(frame.white);
    if (frame.done)
    {
        evolved_ = driver_.commit();
        finished_ = true;
    }
}

void EvolutionAnimation::requestCancel()
{
    if (finished_ || cancelling_)
        return;
    cancelling_ = true;
    cancelFrom_ = white_;
    if (shownEvolved_)
    {
        driver_.showForm(false);
        shownEvolved_ = false;
    }
}

} // namespace pokemon_rpg
