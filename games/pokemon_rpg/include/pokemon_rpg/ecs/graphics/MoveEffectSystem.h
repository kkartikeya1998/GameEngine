#pragma once

#include "engine/assets/AssetHandle.h"
#include "engine/math/Vec2.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct MoveMetadata;

// ---------------------------------------------------------------------------
// MoveEffectSystem — the art of moves (MoveEffects, docs/15_move_effects), for
// any combatant. The systems that run the moves know nothing of it; a move
// without an effect shows none.
// ---------------------------------------------------------------------------
namespace MoveEffectSystem
{
    // "cast": a one-shot on the body of everyone who winds up a move, following it
    // until the windup is over. Then it stays there and plays on. One whose windup
    // is cut short (a hit, the battle's end, its user gone) vanishes.
    // Once per fixed step, after the systems that end a windup and before the step's
    // hits are resolved: a move let go and a hit on its user in one step is a release.
    // `decided`: the battle is, which interrupted every move, so no windup that is
    // over now was let go: each one's effect vanishes.
    void updateCasts(engine::Registry &registry, const engine::AssetDatabase &assets, bool decided = false);

    // "travel": every new WaveComponent and ProjectileComponent gets the set's clip
    // "travel" as its sprite, turned towards where it goes (poseTowards), once. Every
    // WaveEndComponent becomes a one-shot of the set's clip "end", standing as the wave
    // did, and every ProjectileEndComponent one of "impact": over all characters, and
    // mirrored with the way it flew but not turned, as what it shows runs down. After a
    // steep shot that one is thinner, and a second, its mirror image, plays with it on
    // the other side (D165). The marks are gone if there is no clip.
    // A ConeComponent gets "travel" too, posed anew each time, as it turns and goes with
    // its user; a ConeEndComponent becomes "end". A BurstStartComponent becomes two
    // one-shots of "burst", the back of the ring and its front (D167). Before the engine's AnimationSystem, which plays them.
    void update(engine::Registry &registry, const engine::AssetDatabase &assets);

    // "hit": a one-shot of `move`'s hit effect with its middle at `at` (world px).
    void hit(engine::Registry &registry, const engine::AssetDatabase &assets, engine::AssetHandle<MoveMetadata> move,
             engine::Vec2f at);
}

} // namespace pokemon_rpg
