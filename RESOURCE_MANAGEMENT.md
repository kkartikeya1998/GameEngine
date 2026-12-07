# Resource Management

How metadata, textures, fonts and maps are loaded, owned and accessed.
Verified against the source on 2026-12-07.

There are two kinds of resource:
- **Metadata** (JSON-described asset definitions): owned by `AssetDatabase`, immutable after startup.
- **GPU/OS resources** (textures, fonts): owned by the renderer, atlases, a UI font cache, and states.
  Loaded lazily by path.

ECS components reference resources by **string id or path** only. No component owns a
resource, and destroying an entity never unloads anything.

## 1. Metadata pipeline

```
JSON file ──IMetadataSource::load──▶ nlohmann::json
   │                                   (Result<json, AssetError>, no throw)
   ▼
AssetDatabase::loadFile
   ├─ "defaults" merged into each entry (Render, Animation sections only)
   ├─ components.{Render,Collision,Animation,PmdAnimation,Interaction,Item} ─▶ accumulate()
   └─ archetypes ─▶ accumulate()
   (duplicate id across files → WARNING, first one wins)
   ▼
AssetDatabase::finalize
   └─ builds one ComponentAssetRepository<TMetadata> per section
        (TMetadata::fromJson(id, json) for each entry)
```

- `AssetDatabase()` ctor loads a **hardcoded** list from `AssetPaths.h`: object, tileset, item,
  character and species metadata. Then it calls `finalize()`.
- A load failure here becomes `AssetLoadException` (fatal, caught in `main`). `IMetadataSource`
  itself never throws, so a future hot-reload path can handle `Result` directly.
- After `finalize()`, the raw JSON section members are still held (memory kept, not used).

### Repositories
- `ComponentAssetRepository<T>`: an `unordered_map<string, T>` built once in its ctor. `find(id)` returns
  `const T*` or `nullptr`. Read-only after construction.
- `AssetDatabase` exposes typed `findRender/Collision/Animation/Archetype/PmdAnimationSet/Interaction/Item`
  helpers and `renderRepository()`.
- `IAssetRepository` is an empty marker base. `TileRepository` is legacy, not compiled.

### Metadata types (engine/assets/metadata)
| Type | Purpose | Target layer |
|---|---|---|
| `RenderAssetMetadata` / `RenderData` | texture path, rect, source tile size, render scale | engine |
| `CollisionAssetMetadata` / `CollisionData` | box + solid + `MovementMode` flags | engine (minus `MovementMode`) |
| `AnimationAssetMetadata` | packed-strip clips by direction | engine |
| `ArchetypeDefinition` | id→id wiring to the above | engine (extensible) |
| `PmdAnimationSetMetadata`, `PmdDirectionOrder` | PMD sprite-sheet format | game |
| `InteractionAssetMetadata` | interaction definitions | game |
| `ItemMetadata` | item catalog | game |

### Ownership and lifetime
- `Game::assets_` owns `AssetDatabase` and is declared first, so it is destroyed last.
- Consumers hold `const AssetDatabase&` or `const ComponentAssetRepository<T>&` (`RenderSystem`/
  `TileAtlas`, `AnimationSystem`, `MapLoader`, `GameController`, `GameplayEventHandler`) or
  `const T*` from `find`. All stay valid for the whole program, because repositories are never rebuilt.
- If hot-reload is ever added, every cached `const T*` and repository reference must be invalidated.
  Today nothing supports that.

## 2. Textures

| Owner | What | Keyed by | Lifetime |
|---|---|---|---|
| `SFMLRenderer::textureCache_` | every sprite/tile texture drawn | path string | renderer lifetime |
| `SFMLRenderer::missingTexture_` | magenta/black placeholder, built on first miss | — | renderer lifetime |
| `Atlas::texture_` (via `TileAtlas`) | tile spritesheet | — | `RenderSystem` lifetime |

- `SFMLRenderer::getOrLoadTexture(path)` loads on first draw. A failure logs once per path and caches
  a **copy** of the placeholder under that path, so later draws don't retry.
- Duplicate prevention works within the renderer cache. However, `TileAtlas` loads the tile sheet
  independently, and tiles are then drawn by path via the renderer cache. **The tile sheet is loaded twice**,
  and `Atlas::texture_` is never read (`getTileTexture()` has no callers).
- Nothing is unloaded. Textures live until the renderer is destroyed.
- `ResolvedSprite` carries `texturePath` (a string) per draw, and the renderer does a hash lookup per sprite per frame.

## 3. Fonts

- `UIFont::GetShared(path)`: lazy cache in a function-local `static unordered_map<path, sf::Font>`.
  A failed load logs a warning but **caches the empty font**, so it is never retried. The cache is destroyed at static
  destruction, after `main` returns.
- `GameplayState` separately loads its own `sf::Font font_` from `Assets::Fonts::PIXFAY` in `OnEnter`,
  which duplicates the shared cache.

## 4. Maps

- `MapLoader` (game) scans `Assets::MAPS` for `*.json` at construction, records id→path, and
  parses the selected map on `loadInto(registry, map, id)`.
- `World::loadMap` → `Registry::clear()` → `MapLoader::loadInto`. All entities and component pointers from
  the previous map die (see ECS_ARCHITECTURE.md §6). Metadata and textures are unaffected.
- Tile types resolve through `AssetDatabase::findRender/findCollision` by tile type name.

## 5. Paths

`engine/assets/AssetPaths.h` builds absolute paths from the compile-time `PROJECT_ROOT`. The
binary therefore reads assets from the source tree, not the copied `build-*/assets` (CMake copies them at
configure time, but they are unused). The file layout is game-specific (see §6).

## 6. Target (per ARCHITECTURE.md §5)

- `AssetDatabase` becomes generic. The game registers `section name → repository<TMetadata>` and
  supplies the files to load. The engine ctor loads nothing.
- Item, PMD and Interaction metadata, plus `AssetPaths`, move to the game layer.
- `RenderData` default tile size comes from `EngineConfig`, not `GameConstants`.
- Keep the existing ownership model (database outlives all consumers, read-only after finalize).
  No parallel asset manager.
- Follow-ups worth doing during the split, each small:
  - make `TileAtlas` not own a second texture copy;
  - release raw JSON sections after `finalize()`;
  - have `GameplayState` use `UIFont::GetShared`.
