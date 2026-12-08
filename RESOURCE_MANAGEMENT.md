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
AssetDatabase::registerSection<TMetadata>(name[, parser][, FileDefaults])
   ├─ engine ctor: components.{Render (defaults applied), Collision, Animation (defaults applied)}, archetypes
   └─ game (GameAssets::registerAndLoad): components.{PmdAnimation, Interaction, Item}
   ▼
AssetDatabase::loadFile            (game calls it for each file in AssetPaths)
   ├─ each registered section ─▶ accumulate()  ("defaults" merged first if FileDefaults::Apply)
   ├─ unregistered components.* sections ─▶ DEBUG log, skipped
   (duplicate id across files → WARNING, first one wins)
   ▼
AssetDatabase::finalize
   └─ builds one ComponentAssetRepository<TMetadata> per section (parser per entry),
      stores it by type_index, then releases the raw JSON
```

- `Application` builds the database: engine ctor, then `IGame::RegisterAssets` (`PokemonGame` → `GameAssets::registerAndLoad`,
  which registers the game sections and loads the object, tileset, item, character and species files), then `finalize()`.
- A load failure here becomes `AssetLoadException` (fatal, caught in `main`). `IMetadataSource`
  itself never throws, so a future hot-reload path can handle `Result` directly.
- Programmer errors abort with `ENGINE_ASSERT_MSG`: registering a section twice, reusing a metadata type,
  registering or loading after `finalize()`, or `find<T>` for a type that was never registered.

### Repositories
- `ComponentAssetRepository<T>`: an `unordered_map<string, T>` built once in its ctor. `find(id)` returns
  `const T*` or `nullptr`. Read-only after construction.
- `AssetDatabase::find<T>(id)` / `repository<T>()` work for any registered type. `findRender/Collision/
  Animation/Archetype` and `renderRepository()` remain as shorthands for the engine types.
- `IAssetRepository` is an empty marker base; the database holds repositories through it.

### Metadata types
| Type | Purpose | Layer |
|---|---|---|
| `RenderAssetMetadata` / `RenderData` | texture path, rect, source tile size, render scale | engine |
| `CollisionAssetMetadata` / `CollisionData` | box + solid | engine |
| `AnimationAssetMetadata` | packed-strip clips by direction | engine |
| `ArchetypeDefinition` | id→id wiring: typed `render`/`collision`/`animation`, plus every other string field in `fields` for the game's `EntityFactory` field builders (parsed data, so it survives `finalize()`) | engine |
| `PmdAnimationSetMetadata`, `PmdDirectionOrder` | PMD sprite-sheet format | game (`game/content/metadata`) |
| `InteractionAssetMetadata` | interaction definitions | game (`game/content/metadata`) |
| `ItemMetadata` | item catalog | game (`game/content/metadata`) |

### Ownership and lifetime
- `Application::assets_` owns `AssetDatabase` and is declared right after `config_`, before every consumer, so it outlives them.
- It is mutated only while `Application` is being constructed (the game's `RegisterAssets` hook, then `finalize()`). States reach it read-only through
  `EngineServices::assets` (`const AssetDatabase&`, inside the game's `GameContext`).
- Consumers hold `const AssetDatabase&` or `const ComponentAssetRepository<T>&` (`RenderSystem`/
  `TileAtlas`, `AnimationSystem` and its `PmdClipResolver`, `EntityFactory` and its game field builders, `MapLoader`,
  `GameController`, `GameplayEventHandler`, `InteractionManager`, `InventoryState`) or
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

`game/content/AssetPaths.h` builds absolute paths from the compile-time `PROJECT_ROOT`. The
binary therefore reads assets from the source tree, not the copied `build-*/assets` (CMake copies them at
configure time, but they are unused). The file layout is game-specific, so it lives in the game.

## 6. Target (per ARCHITECTURE.md §5)

- ✅ `AssetDatabase` is generic (step 4). The game registers `section name → repository<TMetadata>` and
  supplies the files to load. The engine ctor loads nothing.
- ✅ Item, PMD and Interaction metadata, plus `AssetPaths`, moved to the game layer.
- ✅ `RenderData` default tile size comes from `EngineConfig`, not `GameConstants`.
- Keep the existing ownership model (database outlives all consumers, read-only after finalize).
  No parallel asset manager.
- Follow-ups worth doing during the split, each small:
  - make `TileAtlas` not own a second texture copy;
  - ~~release raw JSON sections after `finalize()`~~ (done in step 4);
  - have `GameplayState` use `UIFont::GetShared`.
