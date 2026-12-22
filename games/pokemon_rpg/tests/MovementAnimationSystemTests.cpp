// Tests for MovementAnimationSystem (pokemon_rpg/ecs/animation/MovementAnimationSystem.h):
// the clip chosen for a movement state, a dash, and the jump clip driven by the
// arc (docs/10_height, H05, D81), and the hurt clip (actor_state M05b, D108). The
// sets come from fixtures/jump_clip/: "hopper" has "jump" (four frames of equal
// length: [0, 0.25), [0.25, 0.5), [0.5, 0.75), [0.75, 1]) and "hurt" (two
// frames, not looping) and "hover" (actor_state M07a), "walker" has none of them. The arc rises for 0.5 s and lands after 1 s.
#include <doctest/doctest.h>

#include <memory>
#include <string>

#include "TestAssets.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/physics/Ballistics.h"
#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::EntityID;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

namespace
{
    const engine::Ballistics::Arc kArc{100.f, 200.f}; // apex at t = 0.5 s, back down at t = 1 s

    struct Fixture
    {
        Fixture() : assets(TestAssets::makeAssets({"jump_clip"})), animation(*assets) {}

        EntityID spawn(const std::string &set, bool elevation = true)
        {
            const EntityID id = registry.create();
            registry.add<SpriteAssetComponent>(id, set, RenderLayer::Characters);
            registry.add<SpriteFrameComponent>(id);
            registry.add<engine::DirectionComponent>(id, engine::Direction::DOWN);
            registry.add<AnimationComponent>(id, "idle");
            registry.add<MovementStateComponent>(id);
            if (elevation)
                registry.add<ElevationComponent>(id);
            return id;
        }

        // MovementAnimationSystem, then AnimationSystem (which picks a driven frame).
        void update(float dt = 0.f)
        {
            MovementAnimationSystem::update(registry, animation, kArc);
            animation.update(registry, dt);
        }

        void airborne(EntityID id, Airborne arc) { registry.get<ElevationComponent>(id)->mode = arc; }
        void moving(EntityID id, MovementState state) { registry.get<MovementStateComponent>(id)->current = state; }
        const AnimationComponent &clip(EntityID id) { return *registry.get<AnimationComponent>(id); }

        std::unique_ptr<engine::AssetDatabase> assets;
        engine::AnimationSystem animation;
        Registry registry;
    };
}

TEST_SUITE("MovementAnimationSystem")
{
    TEST_CASE("on the ground the movement state picks idle, walk or run, on the clock")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.update();
        CHECK(f.clip(e).currentAnimation == "idle");
        CHECK(f.clip(e).playing);
        CHECK_FALSE(f.clip(e).driven);
        f.moving(e, MovementState::Walking);
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");
        f.moving(e, MovementState::Sprinting);
        f.update();
        CHECK(f.clip(e).currentAnimation == "run");
    }

    TEST_CASE("in the air the jump clip is driven by the arc, and held before its last frame until touchdown")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.airborne(e, Airborne{0.f, kArc.v0, 0.f}); // the take-off: frame 0
        f.update();
        CHECK(f.clip(e).currentAnimation == MovementAnimationSystem::kJumpClip);
        CHECK(f.clip(e).driven);
        CHECK_FALSE(f.clip(e).playing);
        CHECK(f.clip(e).currentFrame == 0);

        f.update(5.f); // time alone doesn't move it
        CHECK(f.clip(e).currentFrame == 0);

        f.airborne(e, Airborne{0.f, kArc.v0, 0.3f}); // progress 0.3
        f.update();
        CHECK(f.clip(e).currentFrame == 1);
        f.airborne(e, Airborne{0.f, kArc.v0, 0.5f}); // the apex: 0.5
        f.update();
        CHECK(f.clip(e).currentFrame == 2);
        f.airborne(e, Airborne{0.f, kArc.v0, 0.9f}); // 0.9 would be the landing frame: held
        f.update();
        CHECK(f.clip(e).currentFrame == 2);
    }

    TEST_CASE("steering in the air doesn't change the clip")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.moving(e, MovementState::Sprinting);
        f.airborne(e, Airborne{0.f, kArc.v0, 0.3f});
        f.update();
        CHECK(f.clip(e).currentAnimation == MovementAnimationSystem::kJumpClip);
        CHECK(f.clip(e).currentFrame == 1);
    }

    TEST_CASE("a fall from a top starts at the apex's frame and is held before the landing")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.airborne(e, Airborne{40.f, 0.f, 0.f}); // walked off: progress 0.5
        f.update();
        CHECK(f.clip(e).currentFrame == 2);
        f.airborne(e, Airborne{40.f, 0.f, 0.8f}); // a long fall: progress 1.3
        f.update();
        CHECK(f.clip(e).currentFrame == 2);
    }

    TEST_CASE("standing in the landing recovery shows the last frame - walking or the recovery's end play as usual")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.airborne(e, Airborne{0.f, kArc.v0, 0.5f});
        f.update();
        auto *elevation = f.registry.get<ElevationComponent>(e);
        elevation->mode = Grounded{};
        elevation->recovery = 0.1f;
        f.update();
        CHECK(f.clip(e).currentAnimation == MovementAnimationSystem::kJumpClip);
        CHECK(f.clip(e).driven);
        CHECK(f.clip(e).currentFrame == 3); // the landing crouch

        f.moving(e, MovementState::Walking);
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");
        CHECK(f.clip(e).playing);

        f.moving(e, MovementState::Idle);
        f.update();
        CHECK(f.clip(e).currentFrame == 3);
        elevation->recovery = 0.f;
        f.update();
        CHECK(f.clip(e).currentAnimation == "idle"); // back on the clock
        CHECK(f.clip(e).playing);
        CHECK_FALSE(f.clip(e).driven);
        CHECK(f.clip(e).currentFrame == 0);
    }

    TEST_CASE("a set without jump keeps idle or walk in the air and in the recovery")
    {
        Fixture f;
        const EntityID e = f.spawn("walker");
        f.airborne(e, Airborne{0.f, kArc.v0, 0.3f});
        f.update();
        CHECK(f.clip(e).currentAnimation == "idle");
        CHECK_FALSE(f.clip(e).driven);
        f.moving(e, MovementState::Walking);
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");

        auto *elevation = f.registry.get<ElevationComponent>(e);
        elevation->mode = Grounded{};
        elevation->recovery = 0.1f;
        f.moving(e, MovementState::Idle);
        f.update();
        CHECK(f.clip(e).currentAnimation == "idle");
    }

    TEST_CASE("an entity without an elevation plays its movement clip")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper", false);
        f.moving(e, MovementState::Walking);
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");
    }

    TEST_CASE("a hurt entity plays hurt once, also in the air, and isn't restarted when it has finished (D108)")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.airborne(e, Airborne{0.f, kArc.v0, 0.3f});
        f.moving(e, MovementState::Walking);
        f.registry.add<ActionComponent>(e, ActionComponent{Hurt{0.2f}, std::nullopt});
        f.update();
        CHECK(f.clip(e).currentAnimation == "hurt");
        CHECK_FALSE(f.clip(e).driven);
        f.update(1.f); // well past its 10 sixtieths: it holds its last frame
        const int last = f.clip(e).currentFrame;
        f.update(1.f);
        CHECK(f.clip(e).currentAnimation == "hurt");
        CHECK(f.clip(e).currentFrame == last);

        f.registry.get<ActionComponent>(e)->state = Ready{};
        f.registry.get<ElevationComponent>(e)->mode = Grounded{};
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");
    }

    TEST_CASE("a hurt entity whose set has no hurt clip stands: idle")
    {
        Fixture f;
        const EntityID e = f.spawn("walker");
        f.moving(e, MovementState::Walking);
        f.registry.add<ActionComponent>(e, ActionComponent{Hurt{0.2f}, std::nullopt});
        f.update();
        CHECK(f.clip(e).currentAnimation == "idle");
    }

    TEST_CASE("a move plays its clip before the jump's")
    {
        Fixture f;
        const EntityID e = f.spawn("hopper");
        f.airborne(e, Airborne{0.f, kArc.v0, 0.3f});
        f.registry.add<ActionComponent>(e, ActionComponent{UsingMove{{}, "walk", DashState{}}, std::nullopt});
        f.update();
        CHECK(f.clip(e).currentAnimation == "walk");
        CHECK(f.clip(e).playing);
        CHECK_FALSE(f.clip(e).driven);
    }

    TEST_CASE("a flyer plays hover standing and moving, or its on-foot clips without one (D115)")
    {
        Fixture f;
        const EntityID hopper = f.spawn("hopper");
        const EntityID walker = f.spawn("walker");
        for (EntityID id : {hopper, walker})
        {
            f.registry.add<LocomotionComponent>(id, Flying{}, LocomotionKinds{LocomotionKind::Flying});
            f.registry.get<ElevationComponent>(id)->mode = Hovering{40.f, 0.f};
        }
        f.update();
        CHECK(f.clip(hopper).currentAnimation == "hover");
        CHECK(f.clip(walker).currentAnimation == "idle");
        f.moving(hopper, MovementState::Walking);
        f.moving(walker, MovementState::Walking);
        f.update();
        CHECK(f.clip(hopper).currentAnimation == "hover");
        CHECK(f.clip(walker).currentAnimation == "walk");
        f.moving(hopper, MovementState::Sprinting);
        f.update();
        CHECK(f.clip(hopper).currentAnimation == "hover");
    }
}

} // namespace pokemon_rpg
