#pragma once

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct DropBounceConfig;

// On an item that a beaten Pokemon just left (DropService), until it lies still
// (D195). Runtime only: no file names it. The item's place is fixed from the start:
// only its picture is raised, by z, with a shadow under it (GameplayRenderer,
// ShadowRenderer). It isn't an elevation: only creatures have one.
struct DropBounceComponent
{
    float age = 0.f; // s since it was dropped
    float z = 0.f;   // world px it is drawn above its place: DropBounce::heightAt(age)
};

// ---------------------------------------------------------------------------
// DropBounce — a dropped item jumps up, comes down, bounces a few times and lies
// still: arcs of one gravity, each shorter and lower than the one before, by the
// share of its speed that a landing leaves it (game.json's "dropBounce").
// ---------------------------------------------------------------------------
namespace DropBounce
{
    // How high it is `age` seconds after it was dropped, in tiles; 0 once it lies still.
    float heightAt(float age, const DropBounceConfig &config);

    // From the drop until it lies still, in seconds.
    float seconds(const DropBounceConfig &config);

    // Whether it has come down for the first time: from then on it can be picked up.
    bool hasLanded(const DropBounceComponent &bounce, const DropBounceConfig &config);

    // Moves every bounce on by `dt`, and takes the component off what lies still.
    void update(engine::Registry &registry, const DropBounceConfig &config, float tileSize, float dt);
}

} // namespace pokemon_rpg
