#pragma once

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
// What is left of a battle once it is over. Its own systems don't run any more
// (SystemGroup::Battle), so this ends what they left unfinished. A battle won
// or lost leaves nothing, as its Ending waits for it (D186); one fled from does.
namespace BattleAftermath
{
    // Ends the waves, projectiles, bursts and cones still under way, and the cast
    // effects of windups that were cut short. Moves nothing. Only while no battle
    // runs: everyone's move is over then.
    void endMoves(engine::Registry &registry, const engine::AssetDatabase &assets);
}

} // namespace pokemon_rpg
