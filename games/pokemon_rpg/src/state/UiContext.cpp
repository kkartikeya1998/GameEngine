#include "pokemon_rpg/state/UiContext.h"

#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameContext.h"

namespace pokemon_rpg
{
engine::FontHandle UiContext::font() const
{
    return resources.font(uiFont.generic_string());
}

UiContext uiContextOf(const GameContext &ctx)
{
    return UiContext{ctx.engine.input, ctx.engine.states, ctx.engine.resources, ctx.content.uiFont};
}

} // namespace pokemon_rpg
