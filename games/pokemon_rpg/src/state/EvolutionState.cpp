#include "pokemon_rpg/state/EvolutionState.h"

#include <format>
#include <utility>

#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::FrameTime;
using engine::Key;
using engine::KeyBindings;
using engine::TriggerMode;

EvolutionState::EvolutionState(UiContext ui, const EvolutionConfig &timing, EvolutionService &evolution,
                               EvolutionView view, DoneFn onDone)
    : ui_(ui), bindings_(defaultBindings()), driver_(evolution, view.entity),
      animation_(timing, driver_), onDone_(std::move(onDone))
{
    LOG_INFO(std::format("Creating state: {} into {}", view.fromName, view.intoName));
}

KeyBindings<EvolutionIntent> EvolutionState::defaultBindings()
{
    KeyBindings<EvolutionIntent> bindings;
    auto cancel = std::make_shared<CancelEvolutionCommand>();
    bindings.bind(Key::Escape, cancel, TriggerMode::Press);
    bindings.bind(Key::C, cancel, TriggerMode::Press);
    return bindings;
}

void EvolutionState::onEnter()
{
    LOG_INFO("Entering state");
    animation_.start();
}

void EvolutionState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating state");
    if (bindings_.poll(ui_.input).cancel)
        cancel();
    advance(static_cast<float>(frameTime.dt));
}

void EvolutionState::advance(float dt)
{
    if (done_)
        return;
    animation_.update(dt);
    if (!animation_.finished())
        return;
    done_ = true;
    ui_.states.pop();
    // May push the closing dialogue: applied after the pop, in this same Update.
    if (onDone_)
        onDone_(animation_.evolved());
}

void EvolutionState::ServiceDriver::setWhite(float white)
{
    if (!token_.expired())
        evolution_.setWhite(entity_, white);
}

void EvolutionState::ServiceDriver::showForm(bool evolved)
{
    if (!token_.expired())
        evolution_.showForm(entity_, evolved);
}

bool EvolutionState::ServiceDriver::commit()
{
    return !token_.expired() && evolution_.commit(entity_);
}

void EvolutionState::ServiceDriver::cancel()
{
    if (!token_.expired())
        evolution_.cancel(entity_);
}

} // namespace pokemon_rpg
