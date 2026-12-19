#pragma once

#include <filesystem>

#include "engine/resources/ResourceHandles.h"

namespace engine { class IGameState; }
namespace engine { class InputManager; }
namespace engine { class ResourceCache; }
namespace engine { template <typename State> class StateMachine; }

namespace pokemon_rpg
{
struct GameContext;

// ---------------------------------------------------------------------------
// UiContext — what every overlay needs (D196): its keys, the stack it closes
// itself on, and the UI font. What else one uses is in its constructor, so that
// says what it can change. Only references, cheap to copy: a callback that runs
// later holds a copy. Application owns the first three, PokemonGame the
// manifest with the font's path, and both outlive every state.
// ---------------------------------------------------------------------------
struct UiContext
{
    engine::InputManager &input;
    engine::StateMachine<engine::IGameState> &states;
    engine::ResourceCache &resources;
    const std::filesystem::path &uiFont;

    // The UI font. Loaded at the first call, then kept by the cache, so an
    // overlay asks for it at every draw and one that is never drawn loads none.
    engine::FontHandle font() const;
};

UiContext uiContextOf(const GameContext &ctx);

} // namespace pokemon_rpg
