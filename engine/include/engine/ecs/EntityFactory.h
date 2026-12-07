#pragma once
#include <functional>
#include <string>
#include <vector>
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/AssetError.h"
#include "engine/utility/Result.h"
#include "engine/ecs/Registry.h"
#include "engine/render/RenderLayer.h"

// ---------------------------------------------------------------------------
// EntityFactory — builds an entity's components from an archetype.
//
// The engine wires its own archetype fields (render, collision, animation).
// The game adds a FieldBuilder per extra archetype field it understands
// (e.g. "interaction"); populate() calls it with that field's string value
// when the archetype has the field. Builders are added during setup only;
// populate() is const afterwards.
// ---------------------------------------------------------------------------
class EntityFactory
{
public:
    // Adds the field's component(s) to the entity. Returns false when
    // `value` names an id that doesn't resolve; the factory then logs a
    // warning and the entity is kept without that component.
    using FieldBuilder = std::function<bool(Registry &registry, EntityID id, const std::string &value)>;

    explicit EntityFactory(const AssetDatabase &db) : db_(db) {}

    // Builders run in the order they were added, after the engine's own fields.
    void addFieldBuilder(std::string field, FieldBuilder build);

    // Populates `id` (already created via registry.create()) with whichever
    // components the archetype references. Fails (Result::Err) only when
    // archetypeId itself is unknown — that's the one case where the caller
    // has nothing safe left to do with `id`. A referenced id that fails to
    // resolve is logged as a warning and skipped instead: the entity is
    // still created, just missing that one component, so a single bad
    // reference in content doesn't cascade into losing the whole entity.
    // Caller owns `id` either way — on Err it's still the caller's job to
    // destroy() it.
    Result<void, AssetError> populate(Registry &registry, EntityID id, const std::string &archetypeId,
                                      float x, float y, RenderLayer layer = RenderLayer::Terrain) const;

private:
    struct FieldEntry
    {
        std::string field;
        FieldBuilder build;
    };

    const AssetDatabase &db_;
    std::vector<FieldEntry> fieldBuilders_;
};
