#include "pokemon_rpg/state/FeedbackPopups.h"

#include <algorithm>
#include <format>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/CaptureEvents.h"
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
using engine::EntityID;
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
    // Below a damage number and below its line, in px.
    constexpr float kLineGap = 2.f;
}

FeedbackPopups::FeedbackPopups(EventBus &events, GameSession &session, const AssetDatabase &assets,
                               const HealthBarConfig &bar)
    : session_(session), assets_(assets), bar_(bar)
{
    // Damage numbers and the move's hit effect: a fact from the session's battle, shown by presentation.
    subs_.add(events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        popUpHit(hit.target, hit.position, hit.head, {hit.amount, hit.effectiveness});
        session_.showHit(hit.used, hit.middle);
    }));

    // A move that did nothing: only words, whatever the reason, and no hit effect.
    subs_.add(events.subscribe<MoveHadNoEffect>([this](const MoveHadNoEffect &fact)
    {
        popUpHit(fact.target, fact.position, fact.head, {.amount = 0, .effectiveness = 0.f});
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

    // Why no ball was thrown.
    subs_.add(events.subscribe<ThrowRefused>([this](const ThrowRefused &refused)
    {
        if (const auto *position = session_.world().registry().get<PositionComponent>(refused.thrower))
            session_.popUp(refused.thrower, {position->x, position->y},
                           refused.reason == ThrowRefusal::TeamFull ? "Your team is full" : "No Pokeballs left",
                           Color{255, 255, 255, 255});
    }));

    // Over its head where it stood: it is gone by now, so the popup stays there.
    subs_.add(events.subscribe<PokemonCaught>([this](const PokemonCaught &fact)
    {
        session_.popUp(fact.caught, fact.position, std::format("Caught {}!", assets_.get(fact.species).name),
                       Color{255, 240, 160, 255}, {},
                       fact.head + kLineGap + static_cast<float>(FloatingTextSystem::Style{}.characterSize));
    }));

    // An alert (the "alert" step): "!" centred over the head. The offset is the middle of its top.
    subs_.add(events.subscribe<Alerted>([this](const Alerted &alert)
    {
        const Registry &registry = session_.world().registry();
        const float head = headHeight(registry.get<SpriteFrameComponent>(alert.entity),
                                      registry.get<SpriteAssetComponent>(alert.entity),
                                      registry.get<HealthBarAnchorComponent>(alert.entity));
        constexpr auto size = static_cast<float>(FloatingTextSystem::kMarkerCharacterSize);
        session_.mark(alert.entity, Vec2f{0.f, -(head + kMarkerMargin + size)}, "!",
                      Color{255, 230, 64, 255}, alert.seconds);
    }));
}

void FeedbackPopups::popUpHit(EntityID target, Vec2f position, float head, const DamagePopup::HitFacts &facts)
{
    DamagePopup::HitPopup popup = DamagePopup::of(facts);
    // From the target's health bar upwards: the line, then the number. Heights of a text's top above the position.
    const float aboveBar = -HealthBarRenderer::barRects({0.f, 0.f}, head, 1.f, bar_).border.position.y;
    const float label = popup.label.empty() ? 0.f : kLineGap + static_cast<float>(DamagePopup::kLabelSize);
    const float number = popup.number.empty() ? 0.f : kLineGap + static_cast<float>(popup.size);
    // Under the map's top edge (world y 0) there is less room: they begin lower, over the target (D232).
    const float bar = std::min(aboveBar, position.y - label - number);
    const float line = bar + label;
    if (!popup.number.empty())
        session_.popUp(target, position, std::move(popup.number), popup.color, {popup.size, popup.edge},
                       line + number);
    if (!popup.label.empty())
        session_.popUp(target, position, std::move(popup.label), popup.color, {DamagePopup::kLabelSize, popup.edge},
                       line);
}

} // namespace pokemon_rpg
