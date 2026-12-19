#include "pokemon_rpg/session/SessionSchedule.h"

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/math/Rect.h"

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "engine/ecs/systems/VelocityIntegrationSystem.h"
#include "engine/logging/Logger.h"
#include "engine/math/AABB.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/interaction/InteractionDirector.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAISystem.h"
#include "pokemon_rpg/ecs/battle/BurstSystem.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ConeSystem.h"
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"
#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"
#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"
#include "pokemon_rpg/ecs/interaction/DroppedComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractionSystem.h"
#include "pokemon_rpg/ecs/interaction/ItemPickup.h"
#include "pokemon_rpg/ecs/interaction/WarpSystem.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "pokemon_rpg/ecs/npc/KeepClearSystem.h"
#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/session/BattleAftermath.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CameraComponent;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Stage;
using engine::stageName;
using engine::Vec2f;
namespace CameraSystem = engine::CameraSystem;
namespace DirectionSystem = engine::DirectionSystem;
namespace VelocityIntegrationSystem = engine::VelocityIntegrationSystem;

namespace
{
    // World bounds (pixels) the gameplay camera is clamped to.
    FloatRect mapWorldBounds(const Map &map)
    {
        return FloatRect{{0.f, 0.f},
                             {static_cast<float>(map.getWidth()) * map.getTileSize(),
                              static_cast<float>(map.getHeight()) * map.getTileSize()}};
    }

    // How far what a move sends off may go: a battle's field, or the map.
    FloatRect moveLimits(const SessionContext &ctx)
    {
        const std::optional<BattleArea> field = ctx.battles.atVenue() ? ctx.battles.area() : std::nullopt;
        return field ? field->bounds() : mapWorldBounds(ctx.map);
    }

    // The jump in world units, for MovementSystem.
    VerticalMotion::Jump jumpOf(const SessionContext &ctx)
    {
        return VerticalMotion::jumpOf(ctx.config.jump, ctx.config.tileSize);
    }

    // How the opponents share the fight, in world units (D129).
    BattleAISystem::Tuning battleTuningOf(const SessionContext &ctx)
    {
        return BattleAISystem::tuningOf(ctx.config.battle, ctx.config.tileSize);
    }

    // The flyers' hover in world units, for MovementSystem (D111).
    VerticalMotion::Hover hoverOf(const SessionContext &ctx)
    {
        return VerticalMotion::hoverOf(ctx.config.flight, ctx.config.tileSize);
    }

    // The session's input (move, sprint and the presses) becomes the player's
    // intent (D95): from here on the player moves, attacks and interacts like
    // any other actor. While a battle fades in or out, or is decided, it asks for nothing (D146, D186).
    void playerIntent(SessionContext &ctx)
    {
        const bool held = ctx.battles.phase() == BattlePhase::Intro || ctx.battles.isDecided();
        if (auto *intent = ctx.registry.get<ActorIntentComponent>(ctx.player))
            *intent = held ? ActorIntentComponent{} : ctx.intent;
    }

    void playerMovement(SessionContext &ctx, float dt)
    {
        MovementSystem::update(ctx.registry, ctx.player, ctx.navigation, jumpOf(ctx), hoverOf(ctx), dt);
        SessionSpatial::reindex(ctx.spatial, ctx.registry, ctx.player, ctx.map.getTileSize());
    }

    // Who isn't in the battle leaves its circle and stays out of it (D181). Not in a
    // team's field: who stood there is away, and its edge keeps the others out (D142, D148).
    void keepClear(SessionContext &ctx, float dt)
    {
        if (ctx.battles.atVenue())
            return;
        if (const std::optional<BattleArea> area = ctx.battles.area())
            KeepClearSystem::update(ctx.registry, area->center, area->radius(), dt);
    }

    // Moves every wanderer, then every battle AI that doesn't wander (D61):
    // an opponent needs no WanderAIComponent to walk up to the player. The
    // same call as the player's: each moves by its intent (M03a).
    void aiMovement(SessionContext &ctx, float dt)
    {
        const VerticalMotion::Jump jump = jumpOf(ctx);
        const VerticalMotion::Hover hover = hoverOf(ctx);
        auto move = [&ctx, &jump, &hover, dt](EntityID id)
        {
            MovementSystem::update(ctx.registry, id, ctx.navigation, jump, hover, dt);
            // Before the next creature moves, so it collides with where this one is now.
            SessionSpatial::reindex(ctx.spatial, ctx.registry, id, ctx.map.getTileSize());
        };
        // MovementSystem only reads and writes components; it never adds,
        // removes or destroys, so iterating with each is safe.
        ctx.registry.each<WanderAIComponent>([&move](EntityID id, const WanderAIComponent &) { move(id); });
        ctx.registry.each<BattleAIComponent>([&ctx, &move](EntityID id, const BattleAIComponent &)
        {
            if (!ctx.registry.has<WanderAIComponent>(id))
                move(id);
        });
    }

    // Grants every world item the player's box overlaps; in a battle only what a
    // beaten Pokemon dropped (D185): the others wait until it is over.
    void itemPickups(SessionContext &ctx)
    {
        Registry &registry = ctx.registry;
        auto *playerPos = registry.get<PositionComponent>(ctx.player);
        if (!playerPos)
            return;
        auto *playerCol = registry.get<CollisionComponent>(ctx.player);
        AABB playerBox = playerCol ? playerCol->resolve(playerPos->x, playerPos->y)
                                   : AABB{playerPos->x, playerPos->y, 0.f, 0.f};

        // Hits are gathered first and picked up after the query: pickup destroys
        // the item, and the index must not change while it is being queried.
        std::vector<EntityID> hits;
        const bool onlyDropped = ctx.battles.isRunning();
        ctx.spatial.query(playerBox, [&](EntityID id)
        {
            if (!registry.has<WorldItemComponent>(id) || (onlyDropped && !registry.has<DroppedComponent>(id)))
                return false;
            const auto itemBox = SessionSpatial::boxOf(registry, id, ctx.map.getTileSize());
            if (itemBox && playerBox.intersects(*itemBox))
                hits.push_back(id);
            return false;
        });
        for (EntityID id : hits)
        {
            ItemPickup::pickup(registry, ctx.grantItem, ctx.player, id);
            if (!registry.alive(id))
                ctx.spatial.remove(id);
        }
    }

    // The running battle's step. Before ordinary movement is resolved into
    // facing, after every mover of the step. A defeat may destroy an
    // opponent: it leaves the spatial index at once, as a picked-up item does.
    // An interrupted move may have put a combatant back (D103, D104): it is
    // re-indexed where it is now. Runs `step`, then drops the opponents it
    // destroyed from the spatial index and re-indexes the others. Reserves
    // count too: one can join, or be beaten by other code, in the same step.
    template <typename Step>
    void afterCombatantsStep(SessionContext &ctx, Step step)
    {
        std::vector<EntityID> involved = ctx.registry.collect<CombatantComponent>();
        const std::vector<EntityID> reserves = ctx.registry.collect<ReserveComponent>();
        involved.insert(involved.end(), reserves.begin(), reserves.end());
        step();
        for (EntityID id : involved)
        {
            if (!ctx.registry.alive(id))
                ctx.spatial.remove(id);
            else
                SessionSpatial::reindex(ctx.spatial, ctx.registry, id, ctx.map.getTileSize());
        }
    }

    // The director uses each combatant's attack intent (the player's, copied
    // by PlayerIntent, and the opponents', from BattleAI) after its cooldowns
    // and end checks (D59). Outside a battle nobody uses it: the press is
    // dropped (ConsumeInputPresses clears it at the end of the step).
    void battleCommands(SessionContext &ctx, float dt)
    {
        afterCombatantsStep(ctx, [&] { ctx.battles.update(dt); });
    }

    // The step's hits: damage, faint, and a defeat may destroy an opponent.
    void battleResolve(SessionContext &ctx)
    {
        afterCombatantsStep(ctx, [&] { ctx.battles.resolveHits(ctx.hits); });
    }

    // Follows the player, but not its dash: while it uses a move the camera
    // stays where the motion brings it back to (ActorAction::homeOf: the dash's origin, D60).
    // In a battle's field that fits the view it rests on the field's middle (D152);
    // a larger one it follows the player in, as anywhere.
    void camera(SessionContext &ctx)
    {
        auto *pos = ctx.registry.get<PositionComponent>(ctx.player);
        auto *cam = ctx.registry.get<CameraComponent>(ctx.camera);
        if (!pos || !cam)
            return;
        PositionComponent target = *pos;
        if (const std::optional<Vec2f> home = ActorAction::homeOf(ctx.registry.get<ActionComponent>(ctx.player)))
        {
            target.x = home->x;
            target.y = home->y;
        }
        if (const std::optional<BattleArea> area = ctx.battles.area(); area && ctx.battles.atVenue())
        {
            const Vec2f size = area->bounds().size;
            if (size.x <= cam->viewWidth && size.y <= cam->viewHeight)
            {
                target.x = area->center.x;
                target.y = area->center.y;
            }
        }
        CameraSystem::update(target, mapWorldBounds(ctx.map), *cam);
    }

    // Adds systems to the scheduler, each through the function of its group (D184).
    class Table
    {
    public:
        explicit Table(SessionScheduler &scheduler) : scheduler_(scheduler) {}

        void world(Stage stage, const char *name, SessionScheduler::Fn fn)
        {
            add(stage, name, SystemGroup::World, std::move(fn));
        }
        void battle(Stage stage, const char *name, SessionScheduler::Fn fn)
        {
            add(stage, name, SystemGroup::Battle, [fn = std::move(fn)](SessionContext &ctx, float dt)
                {
                    if (ctx.battles.isRunning())
                        fn(ctx, dt);
                });
        }
        void exploration(Stage stage, const char *name, SessionScheduler::Fn fn)
        {
            add(stage, name, SystemGroup::Exploration, [fn = std::move(fn)](SessionContext &ctx, float dt)
                {
                    if (!ctx.battles.isRunning())
                        fn(ctx, dt);
                });
        }

        std::vector<SessionSystem> takeSystems() { return std::move(systems_); }

    private:
        void add(Stage stage, const char *name, SystemGroup group, SessionScheduler::Fn fn)
        {
            scheduler_.add(stage, name, std::move(fn));
            systems_.push_back({name, group});
        }

        SessionScheduler &scheduler_; // buildSessionSchedule's, which makes and drops this table
        std::vector<SessionSystem> systems_;
    };
}

std::vector<SessionSystem> buildSessionSchedule(SessionScheduler &scheduler)
{
    Table s(scheduler);
    // Simulation, once per fixed step with fixedDt.
    // First: collision and detection below query the index; movers re-index themselves.
    s.world(Stage::FixedUpdate, "SpatialIndex",
          [](SessionContext &ctx, float) { SessionSpatial::rebuild(ctx.spatial, ctx.registry, ctx.map); });
    // Before every mover: the player moves first (D96), by its intent.
    s.world(Stage::FixedUpdate, "PlayerIntent", [](SessionContext &ctx, float) { playerIntent(ctx); });
    s.world(Stage::FixedUpdate, "PlayerMovement", playerMovement);
    // Before CreatureAI, whose swarm members gather around the focus it sets.
    // The leader's new target (CreatureAI) reaches them in the next step.
    s.world(Stage::FixedUpdate, "Swarm",
          [](SessionContext &ctx, float dt) { SwarmSystem::update(ctx.registry, ctx.config, ctx.random, dt); });
    s.world(Stage::FixedUpdate, "CreatureAI",
          [](SessionContext &ctx, float dt) { CreatureAISystem::update(ctx.registry, ctx.config, ctx.random, dt); });
    // After CreatureAI, which skips combatants and reserves, and before
    // AIMovement, which moves the opponents by the move intents it sets. An
    // attack intent is used by BattleCommands in the same step. Only while
    // the battle is Fighting: in its other phases nobody takes a turn (D146).
    s.battle(Stage::FixedUpdate, "BattleAI",
          [](SessionContext &ctx, float dt)
          {
              if (ctx.battles.phase() == BattlePhase::Fighting)
                  BattleAISystem::update(ctx.registry, ctx.navigation, ctx.spatial, ctx.player, battleTuningOf(ctx),
                                         ctx.random, dt);
          });
    // After the brains, whose move intents it turns, and before AIMovement uses
    // them. In every phase: in the Ending too the others stay out.
    s.battle(Stage::FixedUpdate, "KeepClear", keepClear);
    s.world(Stage::FixedUpdate, "AIMovement", aiMovement);
    // Where the battle's systems stand: in the step after a battle's last one it
    // ends what is still in the air, as after a flight, which has no Ending (D186).
    s.exploration(Stage::FixedUpdate, "BattleAftermath",
          [](SessionContext &ctx, float) { BattleAftermath::endMoves(ctx.registry, ctx.assets); });
    // After every move of the step, so the flee distance is where both end up.
    s.battle(Stage::FixedUpdate, "BattleCommands", battleCommands);
    // After every ordinary move, so a dash sees where its target ended up,
    // and before Direction, which then faces the dasher along the dash.
    s.battle(Stage::FixedUpdate, "MoveMotion", [](SessionContext &ctx, float dt)
          { MoveMotionSystem::update(ctx.registry, ctx.navigation, ctx.spatial, ctx.hits, dt); });
    // With the dashes, after every ordinary move: waves go no farther than a battle's field, or the map.
    s.battle(Stage::FixedUpdate, "Wave", [](SessionContext &ctx, float dt)
          { WaveSystem::update(ctx.registry, moveLimits(ctx), ctx.hits, dt); });
    s.battle(Stage::FixedUpdate, "Projectile", [](SessionContext &ctx, float dt)
          { ProjectileSystem::update(ctx.registry, ctx.navigation, ctx.spatial, moveLimits(ctx), ctx.hits, dt); });
    s.battle(Stage::FixedUpdate, "Burst", [](SessionContext &ctx, float dt)
          { BurstSystem::update(ctx.registry, ctx.navigation, ctx.spatial, moveLimits(ctx), ctx.hits, dt); });
    // After every ordinary move too: a jet goes with its user.
    s.battle(Stage::FixedUpdate, "Cone", [](SessionContext &ctx, float dt)
          { ConeSystem::update(ctx.registry, ctx.navigation, ctx.spatial, ctx.hits, dt); });
    // After the windups ran down and before BattleResolve: one cut short in this step
    // is seen as Hurt in the next, so it isn't taken for a move that was let go.
    s.battle(Stage::FixedUpdate, "CastEffect", [](SessionContext &ctx, float)
          { MoveEffectSystem::updateCasts(ctx.registry, ctx.assets, ctx.battles.isDecided()); });
    // Right after the motion: HP changes and the battle can end in the step of the hit (D51).
    s.battle(Stage::FixedUpdate, "BattleResolve", [](SessionContext &ctx, float) { battleResolve(ctx); });
    // After every velocity of the step is set (player and AI), so facing is
    // resolved once per step for everyone, including diagonal wander moves.
    s.world(Stage::FixedUpdate, "Direction", [](SessionContext &ctx, float) { DirectionSystem::update(ctx.registry); });
    // Drifting entities (popups). Entities with a MovementStateComponent are
    // moved by MovementSystem with collision instead.
    s.world(Stage::FixedUpdate, "VelocityIntegration", [](SessionContext &ctx, float dt)
          { VelocityIntegrationSystem::update<MovementStateComponent>(ctx.registry, dt); });
    s.world(Stage::FixedUpdate, "ItemPickup", [](SessionContext &ctx, float) { itemPickups(ctx); });
    // After every move of the step, so the player's box is where it ends up.
    // The change itself waits for the end of the tick.
    s.world(Stage::FixedUpdate, "Warp", [](SessionContext &ctx, float)
          { WarpSystem::update(ctx.registry, ctx.player, ctx.interactions.isRunning(), ctx.changeMap); });
    s.exploration(Stage::FixedUpdate, "InteractionDetect", [](SessionContext &ctx, float)
          { InteractionSystem::update(ctx.registry, ctx.spatial, ctx.player, ctx.events); });
    // After the press: of a press and an entry in one step, the press is
    // published first and starts its script.
    s.world(Stage::FixedUpdate, "TouchDetect",
          [](SessionContext &ctx, float) { InteractionSystem::updateTouch(ctx.registry, ctx.player, ctx.events); });
    // After touch: of entries into both in one step, the touch request is published first.
    s.world(Stage::FixedUpdate, "ProximityDetect", [](SessionContext &ctx, float)
          { InteractionSystem::updateProximity(ctx.registry, ctx.player, ctx.events); });
    s.world(Stage::FixedUpdate, "Lifetime", [](SessionContext &ctx, float dt) { LifetimeSystem::update(ctx.registry, dt); });
    // Last: a press acts in the first fixed step after it, and only once,
    // however many steps the frame runs (a frame with none keeps it). Every
    // actor's presses last one step too (D95); a refused one lives on only in
    // its acceptor's buffer (the jump buffer).
    s.world(Stage::FixedUpdate, "ConsumeInputPresses", [](SessionContext &ctx, float)
          {
              ctx.intent.clearPresses();
              ctx.registry.each<ActorIntentComponent>([](EntityID, ActorIntentComponent &intent)
                                                      { intent.clearPresses(); });
          });

    // Update: timed interaction steps, once per frame with the frame dt.
    s.world(Stage::Update, "InteractionDirector",
          [](SessionContext &ctx, float dt) { ctx.interactions.update(dt); });

    // First after the interaction stages (D69): a script a win continues (the
    // "won" dialogue) is seen as running, and the evolution waits for it.
    s.exploration(Stage::PostUpdate, "EvolutionCheck", [](SessionContext &ctx, float)
          { ctx.progression.update(ctx.interactions.isRunning()); });
    // The jump clip follows the same arc as MovementSystem's jump.
    s.world(Stage::PostUpdate, "MovementAnimation", [](SessionContext &ctx, float)
          { MovementAnimationSystem::update(ctx.registry, ctx.animation, jumpOf(ctx).arc); });
    // Once per frame with the frame dt: the bars are presentation, eased after
    // the fixed steps changed HP.
    s.battle(Stage::PostUpdate, "HealthBar", [](SessionContext &ctx, float dt)
          { HealthBarSystem::update(ctx.registry, ctx.config.battle.healthBar.easeRate, dt); });
    s.world(Stage::PostUpdate, "FloatingText", [](SessionContext &ctx, float) { FloatingTextSystem::update(ctx.registry); });
    // After the fixed steps made and ended the moves' waves, projectiles, bursts and cones, before Animation plays their clips.
    s.world(Stage::PostUpdate, "MoveEffect", [](SessionContext &ctx, float)
          { MoveEffectSystem::update(ctx.registry, ctx.assets); });

    s.world(Stage::Presentation, "Animation", [](SessionContext &ctx, float dt) { ctx.animation.update(ctx.registry, dt); });
    s.world(Stage::Presentation, "Camera", [](SessionContext &ctx, float) { camera(ctx); });
    return s.takeSystems();
}

void logSessionSchedule(const SessionScheduler &scheduler, const std::vector<SessionSystem> &systems)
{
    for (Stage stage : {Stage::Input, Stage::FixedUpdate, Stage::Update, Stage::PostUpdate, Stage::Presentation})
    {
        std::string names;
        for (std::string_view name : scheduler.order(stage))
        {
            if (!names.empty())
                names += " -> ";
            names += name;
        }
        LOG_DEBUG(std::format("Session schedule {}: {}", stageName(stage), names.empty() ? "(none)" : names));
    }
    for (const auto &[group, when] : {std::pair{SystemGroup::Battle, "only in a battle"},
                                      std::pair{SystemGroup::Exploration, "only outside one"}})
    {
        std::string names;
        for (const SessionSystem &system : systems)
        {
            if (system.group != group)
                continue;
            if (!names.empty())
                names += ", ";
            names += system.name;
        }
        LOG_DEBUG(std::format("Session schedule, {}: {}", when, names));
    }
}

} // namespace pokemon_rpg
