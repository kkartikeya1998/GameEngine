#pragma once
#include <functional>
#include <string>

namespace pokemon_rpg
{
// Asks for the scene `sceneId` to replace the current one, with the player at
// its spawn `spawn`. Implemented with GameSession::requestMapChange (applied at
// the end of the tick) and injected by the session, because ecs code may not
// include session.
using MapChangeFn = std::function<void(const std::string &sceneId, const std::string &spawn)>;

} // namespace pokemon_rpg
