#include "pokemon_rpg/state/FeedbackPopups.h"

#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/events/InventoryEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/DamagePopup.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::EventBus;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

namespace
{
    // The marker's gap above the head, in px.
    constexpr float kMarkerMargin = 4.f;
    // Between a damage number and the line below it, in px.
    constexpr float kLineGap = 2.f;
}

FeedbackPopups::FeedbackPopups(EventBus &events, GameSession &session, const AssetDatabase &assets)
    : session_(session), assets_(assets)
{
    // Damage numbers and the move's hit effect: a fact from the session's battle, shown by presentation.
    subs_.add(events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        DamagePopup::HitPopup popup = DamagePopup::of({hit.amount, hit.effectiveness});
        // The line is where a number alone would be, and the number above it: lower down it would cover the body.
        const float lift = popup.label.empty() ? 0.f : static_cast<float>(popup.size) + kLineGap;
        if (!popup.number.empty())
            session_.popUp(hit.target, hit.position, std::move(popup.number), popup.color, {popup.size, popup.edge},
                           lift);
        if (!popup.label.empty())
            session_.popUp(hit.target, hit.position, std::move(popup.label), popup.color,
                           {DamagePopup::kLabelSize, popup.edge});
        session_.showHit(hit.used, hit.middle);
    }));

    // Exp (E05). The level up is LevelUpNotice's, in the HUD.
    subs_.add(events.subscribe<ExperienceGained>([this](const ExperienceGained &gained)
    {
        session_.popUp(gained.entity, gained.position, std::format("+{} Exp", gained.amount),
                       Color{120, 200, 255, 255});
    }));

    // An item picked up, or given by a script.
    subs_.add(events.subscribe<ItemGranted>([this](const ItemGranted &granted)
    {
        const auto *position = session_.world().registry().get<PositionComponent>(granted.owner);
        if (!position)
            return; // gone with its map by now
        const auto *item = assets_.find<ItemMetadata>(granted.itemId);
        session_.popUp(granted.owner, {position->x, position->y},
                       std::format("+{} {}", granted.quantity, item ? item->name : granted.itemId),
                       Color{255, 240, 160, 255});
    }));

    // An alert (the "alert" step): "!" centred over the head. The offset is the middle of its top.
    subs_.add(events.subscribe<Alerted>([this](const Alerted &alert)
    {
        const Registry &registry = session_.world().registry();
        const float head = HealthBarRenderer::anchorHeight(registry.get<SpriteFrameComponent>(alert.entity),
                                                           registry.get<SpriteAssetComponent>(alert.entity),
                                                           registry.get<HealthBarAnchorComponent>(alert.entity));
        constexpr auto size = static_cast<float>(FloatingTextSystem::kMarkerCharacterSize);
        session_.mark(alert.entity, Vec2f{0.f, -(head + kMarkerMargin + size)}, "!",
                      Color{255, 230, 64, 255}, alert.seconds);
    }));
}

} // namespace pokemon_rpg
