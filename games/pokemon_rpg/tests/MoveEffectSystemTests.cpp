// Tests for MoveEffectSystem, OneShotEffect and poseTowards (pokemon_rpg/ecs/graphics/):
// the art of moves. fixtures/move_effects/: the wave move "splash", whose effects
// are all the set fx/splash, frames of 32 x 16: "travel" is frames 1 and 2, "end"
// 3 and 4 (0.3 s), "cast" 0 (0.5 s), "hit" 2 and 3 (0.5 s).
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TestAssets.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AnimationSystem;
using engine::CollisionComponent;
using engine::EntityID;
using engine::IntRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;
using engine::kUnbounded;

namespace
{
    struct Fixture
    {
        std::unique_ptr<engine::AssetDatabase> assets = TestAssets::makeAssets({"creatures", "move_effects"});
        Registry registry;

        EntityID wave(const char *move, Vec2f dir)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, 100.f, 100.f);
            WaveComponent wave;
            wave.move = assets->handle<MoveMetadata>(move);
            wave.dir = dir;
            wave.shape = WaveShape{200.f, 400.f, 96.f, 32.f, 16.f};
            wave.z = 12.f;
            registry.add<WaveComponent>(id, wave);
            return id;
        }

        // At (100, 100) with a box of 16 x 10, 20 high: its body's middle is (100, 85).
        EntityID fighter(BattleSide side = BattleSide::Player)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, 100.f, 100.f);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 10.f).sizeZ = 20.f;
            registry.add<ActionComponent>(id);
            registry.add<CombatantComponent>(id).side = side;
            return id;
        }

        void windUp(EntityID id, const char *move, MotionState motion = WaveState{})
        {
            REQUIRE(ActorAction::start(*registry.get<ActionComponent>(id),
                                       UsingMove{assets->handle<MoveMetadata>(move), "attack", std::move(motion)}));
        }

        std::vector<EntityID> sprites() { return registry.collect<SpriteAssetComponent>(); }
        void casts() { MoveEffectSystem::updateCasts(registry, *assets); }
        Vec2f at(EntityID id)
        {
            const auto *pos = registry.get<PositionComponent>(id);
            return {pos->x, pos->y};
        }
        std::string clip(EntityID id) { return registry.get<AnimationComponent>(id)->currentAnimation; }
    };
}

TEST_SUITE("MoveEffect")
{
    TEST_CASE("art turns with the aim on the right side, from up to down, and is mirrored on the left (D160)")
    {
        constexpr float d = 0.70710678f;
        struct Case
        {
            Vec2f dir;
            float rotation;
            bool mirrored;
        };
        for (const Case &c : {Case{{1.f, 0.f}, 0.f, false}, Case{{0.f, -1.f}, -90.f, false},
                              Case{{0.f, 1.f}, 90.f, false}, Case{{d, -d}, -45.f, false},
                              Case{{-1.f, 0.f}, 0.f, true}, Case{{-d, -d}, -45.f, true}, Case{{-d, d}, 45.f, true}})
        {
            CAPTURE(c.dir.x);
            CAPTURE(c.dir.y);
            const EffectPoseComponent pose = poseTowards(c.dir, 5.f);
            CHECK(pose.rotation == doctest::Approx(c.rotation));
            CHECK(pose.mirrored == c.mirrored);
            CHECK(pose.z == 5.f);
        }
    }

    TEST_CASE("a wave gets its move's travel clip, towards where it goes, and keeps it")
    {
        Fixture f;
        const EntityID wave = f.wave("splash", {-1.f, 0.f});
        MoveEffectSystem::update(f.registry, *f.assets);

        const auto *sprite = f.registry.get<SpriteAssetComponent>(wave);
        REQUIRE(sprite != nullptr);
        CHECK(sprite->assetId == "fx/splash");
        CHECK(sprite->layer == RenderLayer::Characters);
        CHECK(sprite->renderScale == f.assets->find<AnimationSet>("fx/splash")->scale);
        CHECK(sprite->sortOffset == 24.f);
        REQUIRE(f.registry.has<EffectPoseComponent>(wave));
        CHECK(f.registry.get<EffectPoseComponent>(wave)->mirrored);
        CHECK(f.registry.get<EffectPoseComponent>(wave)->z == 12.f);

        AnimationSystem animation(*f.assets);
        animation.update(f.registry, 0.f);
        CHECK(f.registry.get<SpriteFrameComponent>(wave)->textureRect == IntRect{{32, 0}, {32, 16}});
        animation.update(f.registry, 0.15f);
        MoveEffectSystem::update(f.registry, *f.assets); // doesn't start it again
        CHECK(f.registry.get<AnimationComponent>(wave)->currentFrame == 1);
        animation.update(f.registry, 1.f);
        CHECK(f.registry.get<SpriteFrameComponent>(wave)->textureRect == IntRect{{64, 0}, {32, 16}}); // held
    }

    TEST_CASE("a wave whose move has no effect gets no sprite")
    {
        Fixture f;
        const EntityID plain = f.wave("tackle", {1.f, 0.f});
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK_FALSE(f.registry.has<SpriteAssetComponent>(plain));
    }

    TEST_CASE("a one-shot plays its clip once, can be drawn at once, is in nobody's way and is then gone")
    {
        Fixture f;
        CHECK(OneShotEffect::spawn(f.registry, *f.assets, {.set = "fx/none", .clip = "hit"}) == engine::NullEntity);
        CHECK(OneShotEffect::spawn(f.registry, *f.assets, {.set = "fx/splash", .clip = "none"}) == engine::NullEntity);
        CHECK(f.sprites().empty());

        const EntityID id =
            OneShotEffect::spawn(f.registry, *f.assets, {.set = "fx/splash", .clip = "hit", .position = {50.f, 60.f}});
        REQUIRE(f.registry.alive(id));
        CHECK(f.at(id) == Vec2f{50.f, 60.f});
        CHECK_FALSE(f.registry.has<CollisionComponent>(id));
        const auto *frame = f.registry.get<SpriteFrameComponent>(id);
        CHECK(frame->textureRect == IntRect{{64, 0}, {32, 16}});
        CHECK_FALSE(frame->texturePath.empty());
        CHECK(frame->offset == Vec2f{0.f, 8.f});

        LifetimeSystem::update(f.registry, 0.45f);
        CHECK(f.registry.alive(id));
        LifetimeSystem::update(f.registry, 0.1f);
        CHECK_FALSE(f.registry.alive(id));
    }

    TEST_CASE("animate plays the clips of one-shots only")
    {
        Fixture f;
        const EntityID wave = f.wave("splash", {1.f, 0.f});
        MoveEffectSystem::update(f.registry, *f.assets);
        const EntityID shot = OneShotEffect::spawn(f.registry, *f.assets, {.set = "fx/splash", .clip = "hit"});
        AnimationSystem animation(*f.assets);
        OneShotEffect::animate(f.registry, animation, 0.3f);
        CHECK(f.registry.get<SpriteFrameComponent>(shot)->textureRect == IntRect{{96, 0}, {32, 16}});
        CHECK(f.registry.get<AnimationComponent>(wave)->currentFrame == 0);
        CHECK(f.registry.get<AnimationComponent>(wave)->elapsed == 0.f);
    }

    TEST_CASE("a wave covers whoever is less than half way to its lowest point in front of it, however it is turned (D194)")
    {
        Fixture f;
        const EntityID down = f.wave("splash", {0.f, 1.f}); // 32 deep
        const EntityID slanting = f.wave("splash", {0.6f, -0.8f});
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK(f.registry.get<SpriteAssetComponent>(down)->sortOffset == 8.f);
        CHECK(f.registry.get<SpriteAssetComponent>(slanting)->sortOffset == doctest::Approx((57.6f + 25.6f) / 4.f));
    }

    TEST_CASE("where a wave was over its end is played once, standing as the wave did")
    {
        Fixture f;
        const EntityID mark = f.registry.create();
        f.registry.add<PositionComponent>(mark, 70.f, 80.f);
        f.registry.add<WaveEndComponent>(
            mark, WaveEndComponent{f.assets->handle<MoveMetadata>("splash"), {-1.f, 0.f}, 12.f, WaveShape{200.f, 400.f, 96.f, 32.f, 16.f}});
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK(f.registry.collect<WaveEndComponent>().empty());
        REQUIRE(f.sprites().size() == 1);
        const EntityID end = f.sprites()[0];
        CHECK(f.clip(end) == MoveEffects::kEndClip);
        CHECK(f.at(end) == Vec2f{70.f, 80.f});
        CHECK(f.registry.get<SpriteAssetComponent>(end)->layer == RenderLayer::Characters);
        CHECK(f.registry.get<SpriteAssetComponent>(end)->sortOffset == 24.f);
        CHECK(f.registry.get<EffectPoseComponent>(end)->mirrored);
        CHECK(f.registry.get<EffectPoseComponent>(end)->z == 12.f);
        CHECK(f.registry.get<LifetimeComponent>(end)->remainingSeconds == doctest::Approx(0.3f));

        Fixture g; // a move without art
        const EntityID plain = g.registry.create();
        g.registry.add<PositionComponent>(plain, 0.f, 0.f);
        g.registry.add<WaveEndComponent>(plain, WaveEndComponent{g.assets->handle<MoveMetadata>("tackle"), {}, 0.f, {}});
        MoveEffectSystem::update(g.registry, *g.assets);
        CHECK_FALSE(g.registry.alive(plain));
        CHECK(g.sprites().empty());
    }

    TEST_CASE("a projectile shows its move's art turned with its way - its impact is upright, over all, and only once")
    {
        Fixture f;
        const EntityID flying = f.registry.create();
        f.registry.add<PositionComponent>(flying, 70.f, 80.f);
        ProjectileComponent projectile;
        projectile.move = f.assets->handle<MoveMetadata>("spit");
        projectile.dir = {-0.6f, 0.8f};
        projectile.z = 16.f;
        f.registry.add<ProjectileComponent>(flying, projectile);
        MoveEffectSystem::update(f.registry, *f.assets);
        REQUIRE(f.registry.has<SpriteAssetComponent>(flying));
        CHECK(f.clip(flying) == MoveEffects::kTravelClip);
        CHECK(f.registry.get<SpriteAssetComponent>(flying)->layer == RenderLayer::Characters);
        CHECK(f.registry.get<EffectPoseComponent>(flying)->rotation == doctest::Approx(53.13f));
        CHECK(f.registry.get<EffectPoseComponent>(flying)->mirrored);
        CHECK(f.registry.get<EffectPoseComponent>(flying)->z == 16.f);

        f.registry.destroy(flying);
        const EntityID mark = f.registry.create();
        f.registry.add<PositionComponent>(mark, 70.f, 80.f);
        f.registry.add<ProjectileEndComponent>(mark, ProjectileEndComponent{projectile.move, projectile.dir, 16.f});
        MoveEffectSystem::update(f.registry, *f.assets);
        MoveEffectSystem::hit(f.registry, *f.assets, projectile.move, {70.f, 80.f}); // the hit shows nothing more
        CHECK(f.registry.collect<ProjectileEndComponent>().empty());
        REQUIRE(f.sprites().size() == 2); // a steep shot: its two sides
        for (const EntityID impact : f.sprites())
        {
            CHECK(f.clip(impact) == MoveEffects::kImpactClip);
            CHECK(f.at(impact) == Vec2f{70.f, 80.f});
            CHECK(f.registry.get<SpriteAssetComponent>(impact)->layer == RenderLayer::Projectiles);
            CHECK(f.registry.get<EffectPoseComponent>(impact)->rotation == 0.f);
            CHECK(f.registry.get<EffectPoseComponent>(impact)->z == 16.f);
            CHECK(f.registry.has<LifetimeComponent>(impact));
        }
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK(f.sprites().size() == 2);
    }

    TEST_CASE("the steeper the shot, the thinner its impact and the wider the mirrored one on the other side (D165)")
    {
        struct Case
        {
            Vec2f dir;
            bool mirrored; // the one on the side the shot came from
            float width;
            float other; // the width of the second, 0 for none
        };
        for (const Case &c : {Case{{1.f, 0.f}, false, 1.f, 0.f}, Case{{-1.f, 0.f}, true, 1.f, 0.f},
                              Case{{0.96f, 0.28f}, false, 0.888f, 0.f}, // too little for a second
                              Case{{0.8f, -0.6f}, false, 0.76f, 0.36f}, Case{{-0.6f, 0.8f}, true, 0.68f, 0.48f},
                              Case{{0.f, -1.f}, false, 0.6f, 0.6f}, Case{{0.f, 1.f}, false, 0.6f, 0.6f}})
        {
            CAPTURE(c.dir.x);
            CAPTURE(c.dir.y);
            Fixture f;
            const EntityID mark = f.registry.create();
            f.registry.add<PositionComponent>(mark, 70.f, 80.f);
            f.registry.add<ProjectileEndComponent>(
                mark, ProjectileEndComponent{f.assets->handle<MoveMetadata>("spit"), c.dir, 16.f});
            MoveEffectSystem::update(f.registry, *f.assets);
            const std::vector<EntityID> shown = f.sprites();
            REQUIRE(shown.size() == (c.other > 0.f ? 2 : 1));
            const auto *first = f.registry.get<EffectPoseComponent>(shown[0]);
            CHECK(first->mirrored == c.mirrored);
            CHECK(first->stretchX == doctest::Approx(c.width));
            if (shown.size() == 2)
            {
                const auto *second = f.registry.get<EffectPoseComponent>(shown[1]);
                CHECK(second->mirrored == !c.mirrored);
                CHECK(second->stretchX == doctest::Approx(c.other));
            }
        }
    }

    TEST_CASE("a burst is two one-shots: the back of the ring behind its middle, its front before it")
    {
        Fixture f;
        const EntityID mark = f.registry.create();
        f.registry.add<PositionComponent>(mark, 70.f, 80.f);
        f.registry.add<BurstStartComponent>(
            mark, BurstStartComponent{f.assets->handle<MoveMetadata>("blast"), {96.f, 32.f}, 12.f});
        MoveEffectSystem::update(f.registry, *f.assets);
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK(f.registry.collect<BurstStartComponent>().empty());
        const std::vector<EntityID> halves = f.sprites();
        REQUIRE(halves.size() == 2);
        for (const EntityID id : halves)
        {
            const auto *pose = f.registry.get<EffectPoseComponent>(id);
            const bool back = pose->part == EffectPart::Above;
            CHECK(f.clip(id) == MoveEffects::kBurstClip);
            CHECK(f.at(id) == Vec2f{70.f, 80.f});
            CHECK(f.registry.get<SpriteAssetComponent>(id)->layer == RenderLayer::Characters);
            CHECK(f.registry.get<SpriteAssetComponent>(id)->sortOffset == (back ? -32.f : 32.f));
            CHECK(pose->z == 12.f);
            CHECK(pose->cut == 16.f);
            CHECK(pose->rotation == 0.f);
            CHECK(f.registry.get<LifetimeComponent>(id)->remainingSeconds == doctest::Approx(0.4f));
        }
        CHECK(f.registry.get<EffectPoseComponent>(halves[0])->part !=
              f.registry.get<EffectPoseComponent>(halves[1])->part);
    }

    TEST_CASE("a cone's art is posed anew as it turns, behind its user on the way up and in front otherwise - then its end")
    {
        Fixture f;
        const EntityID user = f.fighter();
        f.registry.add<SpriteAssetComponent>(user, "none", RenderLayer::Characters).sortOffset = -5.f; // its depth: 95
        const EntityID jet = f.registry.create();
        f.registry.add<PositionComponent>(jet, 108.f, 90.f);
        ConeComponent cone;
        cone.attacker = user;
        cone.move = f.assets->handle<MoveMetadata>("breath");
        cone.dir = {-0.6f, 0.8f};
        cone.shape = ConeShape{100.f, 40.f, 600.f, 0.5f, 16.f};
        cone.z = 4.f;
        f.registry.add<ConeComponent>(jet, cone);
        const auto depth = [&](EntityID id) { return f.at(id).y + f.registry.get<SpriteAssetComponent>(id)->sortOffset; };
        MoveEffectSystem::update(f.registry, *f.assets);
        REQUIRE(f.registry.has<SpriteAssetComponent>(jet));
        CHECK(f.clip(jet) == MoveEffects::kTravelClip);
        CHECK(f.registry.get<EffectPoseComponent>(jet)->rotation == doctest::Approx(53.13f));
        CHECK(f.registry.get<EffectPoseComponent>(jet)->mirrored);
        CHECK(f.registry.get<EffectPoseComponent>(jet)->z == 12.f);
        CHECK(depth(jet) == doctest::Approx(95.f + 1.f + 80.f + 10.f)); // before whoever it goes over

        f.registry.get<ConeComponent>(jet)->dir = {0.f, -1.f};
        MoveEffectSystem::update(f.registry, *f.assets);
        CHECK(f.registry.get<EffectPoseComponent>(jet)->rotation == doctest::Approx(-90.f));
        CHECK_FALSE(f.registry.get<EffectPoseComponent>(jet)->mirrored);
        CHECK(depth(jet) == doctest::Approx(94.f));

        f.registry.destroy(jet);
        for (const bool gone : {false, true})
        {
            if (gone)
                f.registry.destroy(user);
            const EntityID mark = f.registry.create();
            f.registry.add<PositionComponent>(mark, 108.f, 90.f);
            f.registry.add<ConeEndComponent>(mark, ConeEndComponent{user, cone.move, {0.f, -1.f}, cone.shape, 4.f});
            MoveEffectSystem::update(f.registry, *f.assets);
            CHECK(f.registry.collect<ConeEndComponent>().empty());
            const std::vector<EntityID> shown = f.registry.collect<OneShotComponent>();
            REQUIRE(shown.size() == 1);
            CHECK(f.clip(shown[0]) == MoveEffects::kEndClip);
            CHECK(f.registry.get<EffectPoseComponent>(shown[0])->rotation == doctest::Approx(-90.f));
            CHECK(f.registry.get<EffectPoseComponent>(shown[0])->z == 12.f);
            CHECK(depth(shown[0]) == doctest::Approx(gone ? 89.f : 94.f));
            f.registry.destroy(shown[0]);
        }
    }

    TEST_CASE("a cast is on its user's body, whichever side it is on, follows it in the windup and plays on after it")
    {
        for (const BattleSide side : {BattleSide::Player, BattleSide::Opponent})
        {
            Fixture f;
            const EntityID user = f.fighter(side);
            f.casts();
            CHECK(f.sprites().empty());
            f.windUp(user, "splash");
            f.casts();
            f.casts();
            REQUIRE(f.sprites().size() == 1); // one for the windup
            const EntityID cast = f.sprites()[0];
            CHECK(f.clip(cast) == MoveEffects::kCastClip);
            CHECK(f.at(cast) == Vec2f{100.f, 85.f});

            f.registry.get<PositionComponent>(user)->x = 140.f;
            f.casts();
            CHECK(f.at(cast) == Vec2f{140.f, 85.f});

            ActorAction::finish(*f.registry.get<ActionComponent>(user)); // let go
            f.casts();
            f.registry.get<PositionComponent>(user)->x = 180.f;
            // A hit from here on doesn't take it away.
            (void)ActorAction::hurt(*f.registry.get<ActionComponent>(user), 0.2f);
            f.casts();
            REQUIRE(f.registry.alive(cast));
            CHECK(f.at(cast) == Vec2f{140.f, 85.f});

            ActorAction::finish(*f.registry.get<ActionComponent>(user));
            f.windUp(user, "splash"); // the next one has its own
            f.casts();
            CHECK(f.sprites().size() == 2);
        }
    }

    TEST_CASE("a cast whose windup is cut short is gone: by a hit, the battle's end or its user's")
    {
        for (const int how : {0, 1, 2})
        {
            CAPTURE(how);
            Fixture f;
            const EntityID user = f.fighter();
            f.windUp(user, "splash");
            f.casts();
            REQUIRE(f.sprites().size() == 1);
            if (how == 0)
                (void)ActorAction::hurt(*f.registry.get<ActionComponent>(user), 0.2f);
            else if (how == 1)
            {
                (void)ActorAction::interrupt(*f.registry.get<ActionComponent>(user), InterruptReason::BattleEnded);
                f.registry.remove<CombatantComponent>(user);
            }
            else
                f.registry.destroy(user);
            f.casts();
            CHECK(f.sprites().empty());
        }
    }

    TEST_CASE("once the battle is decided a cast not let go is gone, and one let go before plays on (D186)")
    {
        Fixture f;
        const EntityID cut = f.fighter();
        const EntityID letGo = f.fighter(BattleSide::Opponent);
        f.windUp(letGo, "splash");
        f.casts();
        REQUIRE(f.sprites().size() == 1);
        const EntityID released = f.sprites()[0];
        ActorAction::finish(*f.registry.get<ActionComponent>(letGo));
        f.windUp(cut, "splash");
        f.casts();
        REQUIRE(f.sprites().size() == 2);

        (void)ActorAction::interrupt(*f.registry.get<ActionComponent>(cut), InterruptReason::BattleEnded); // still a combatant
        MoveEffectSystem::updateCasts(f.registry, *f.assets, true);
        CHECK(f.sprites() == std::vector<EntityID>{released});
    }

    TEST_CASE("a dash shows its cast in its windup only, and a move without one shows none")
    {
        Fixture f;
        const EntityID user = f.fighter();
        DashState dash;
        dash.phase = DashPhase::Windup;
        f.windUp(user, "splash", dash);
        f.casts();
        REQUIRE(f.sprites().size() == 1);
        ActorAction::motion<DashState>(f.registry.get<ActionComponent>(user))->phase = DashPhase::Out;
        f.registry.get<PositionComponent>(user)->x = 150.f;
        f.casts();
        REQUIRE(f.sprites().size() == 1);
        CHECK(f.at(f.sprites()[0]) == Vec2f{100.f, 85.f}); // the rush leaves it behind

        Fixture g;
        g.windUp(g.fighter(), "tackle");
        g.casts();
        CHECK(g.sprites().empty());
    }

    TEST_CASE("a hit plays the move's hit effect where it is told - a move without one, and no move, play nothing")
    {
        Fixture f;
        MoveEffectSystem::hit(f.registry, *f.assets, f.assets->handle<MoveMetadata>("splash"), {30.f, 40.f});
        REQUIRE(f.sprites().size() == 1);
        CHECK(f.clip(f.sprites()[0]) == MoveEffects::kHitClip);
        CHECK(f.at(f.sprites()[0]) == Vec2f{30.f, 40.f});
        MoveEffectSystem::hit(f.registry, *f.assets, f.assets->handle<MoveMetadata>("tackle"), {30.f, 40.f});
        MoveEffectSystem::hit(f.registry, *f.assets, {}, {30.f, 40.f});
        CHECK(f.sprites().size() == 1);
    }

    TEST_CASE("the middle of a body is raised by its z and half its height - one without a height stays on the ground")
    {
        Fixture f;
        const EntityID id = f.fighter();
        f.registry.add<ElevationComponent>(id).z = 6.f;
        CHECK(bodyMiddle(f.registry, id) == Vec2f{100.f, 79.f});
        f.registry.get<CollisionComponent>(id)->sizeZ = kUnbounded;
        CHECK(bodyMiddle(f.registry, id) == Vec2f{100.f, 89.f});
        CHECK_FALSE(bodyMiddle(f.registry, f.registry.create()).has_value());
    }
}

} // namespace pokemon_rpg
