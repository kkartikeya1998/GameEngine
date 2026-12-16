#include "pokemon_rpg/state/FeedbackPopups.h"

#include <format>
#include <utility>

#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/DamagePopup.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::EventBus;

FeedbackPopups::FeedbackPopups(EventBus &events, GameSession &session, const GameConfig &config)
    : session_(session), config_(config)
{
    // Damage numbers: a fact from the session's battle, shown by presentation.
    subs_.add(events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        DamagePopup::Text popup = DamagePopup::of(hit.amount, hit.effectiveness);
        session_.popUp(hit.target, hit.position, std::move(popup.text), popup.color);
    }));

    // Exp and level ups (E05): the level line sits above the exp line.
    subs_.add(events.subscribe<ExperienceGained>([this](const ExperienceGained &gained)
    {
        session_.popUp(gained.entity, gained.position, std::format("+{} Exp", gained.amount),
                       Color{120, 200, 255, 255});
    }));
    subs_.add(events.subscribe<LeveledUp>([this](const LeveledUp &up)
    {
        session_.popUp(up.entity, {up.position.x, up.position.y - config_.tileSize * 0.25f},
                       std::format("Lv. {}!", up.level), Color{255, 215, 64, 255});
    }));
}

} // namespace pokemon_rpg
