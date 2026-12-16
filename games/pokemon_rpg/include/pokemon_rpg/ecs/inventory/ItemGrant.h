#pragma once
#include <functional>
#include <string>

#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
// Grants `quantity` of itemId to `owner`. Returns false if the grant was
// refused (nothing changed). Implemented with InventoryService::grant and
// injected by its owner, because ecs code may not include domain (D14).
using ItemGrantFn = std::function<bool(engine::EntityID owner, const std::string &itemId, int quantity)>;

} // namespace pokemon_rpg
