#include "pokemon_rpg/state/LevelUpNotice.h"

#include "engine/events/EventBus.h"
#include "pokemon_rpg/events/PartyEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"

namespace pokemon_rpg
{
using engine::EventBus;

LevelUpNotice::LevelUpNotice(EventBus &events, const GameSession &session) : session_(session)
{
    subs_.add(events.subscribe<LeveledUp>([this](const LeveledUp &up)
    {
        if (up.entity != session_.player())
            return;
        level_ = up.level;
        elapsed_ = 0.f;
    }));
    subs_.add(events.subscribe<PartyChanged>([this](const PartyChanged &party)
    {
        if (party.change == PartyChange::Leads && party.player == session_.player())
            elapsed_ = kSeconds;
    }));
}

void LevelUpNotice::update(float dt)
{
    if (elapsed_ < kSeconds)
        elapsed_ += dt;
}

std::optional<PlayerHudRenderer::Notice> LevelUpNotice::shown() const
{
    if (elapsed_ >= kSeconds)
        return std::nullopt;
    return PlayerHudRenderer::Notice{level_, elapsed_ / kSeconds};
}

} // namespace pokemon_rpg
