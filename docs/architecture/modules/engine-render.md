# Engine Render

> *Changed in S23:* textures (and fonts) are owned by the engine `ResourceCache` (`engine/resources/`, owned by
> `Application`, D33), not by `SFMLRenderer`: its texture map, placeholder and warned set are gone, and it draws
> `ResolvedSprite::texture` (a `TextureHandle`) or looks `texturePath` up in the cache. `Atlas` holds the tile sheet's
> `TextureHandle` (the tile sheet is loaded once; it still throws if the sheet doesn't load), and tile sprites carry
> it. `RenderSystem` and `SFMLRenderer` take `ResourceCache&`. Queued text borrows fonts from the cache, which
> outlives the renderer and every state.
>
> *Changed in S24:* the public render API speaks engine types (D34): `Vec2f`/`IntRect`/`FloatRect`
> (`engine/math/`), `Color` (`engine/render/Color.h`), `TextureHandle`/`FontHandle`. `submitText` takes a
> `FontHandle` and queues a `ResolvedText` (plain data; no `sf::Text`, no borrowed font); `submit` fills a sprite's
> texture handle from its path through the cache. `IRenderer::drawText(const ResolvedText&)`,
> `drawRect(..., Color, ...)`, `Vec2f viewportSize()`. `SFMLRenderer.h` moved to `engine/src/render/` (engine-private,
> with `resources/ResourceStorage.h`, the cache's SFML objects) and is the only code turning draw data into SFML
> calls. `SpriteRegion` lost its unused `tile_size`/`texture`. `drawDebugRect` draws all four rings.
> `check_engine_boundary` fails on SFML in public render/ecs/assets/resources/math headers (except `sf::Event`
> until S25).
>
> *Changed in S25:* `IRenderer::pollEvent()` returns `std::optional<WindowEvent>` (engine type, D35; `SFMLRenderer`
> translates and skips unused SFML events, key repeat off). `RenderSystem::pollEvent` is removed; `Application` pumps
> the backend directly. No `sf::` is left in public render headers, and the boundary rule has no exception.
>
> *Changed in S26:* the queue is POD `DrawCommand{key, index, kind}` sorted by a 64-bit `SortKey`
> (`pass | layer | z | texture`), with payloads in per-kind vectors; debug rects are pass 1 of the same list (D36).
> `IRenderer::drawEntity` → `drawSprite(const SpriteDraw&)`; `RenderAnchor` lives in `DrawCommands.h`. `submit` culls
> world sprites outside the camera view + one tile; `Culling::visibleTiles` gives callers the visible tile range;
> `lastFrameStats()` counts submitted/culled draws (logged at DEBUG every 5 s in Debug builds). Within one
> (pass, layer, z), untextured draws come first, then by texture, then submission order.

## 1. Overview

The engine's 2D rendering layer. It collects draw requests during a frame, sorts them by layer and depth, and draws them through a backend interface. Three parts make it up:

- **`RenderSystem`**, the front end states talk to. It queues sprites, tiles, rectangles and text, holds the current camera, and at `endFrame()` sorts and draws everything in three passes (world, debug, screen space).
- **`IRenderer`**, the backend contract, with **`SFMLRenderer`** as the only implementation. It owns the window, the texture cache and the "missing texture" placeholder.
- **`TileAtlas`**, which resolves a tile name to a source rectangle on the single tile sheet, using the `Render` repository from [engine-assets](engine-assets.md).

The renderer knows **nothing about the ECS, the world or game states**. Callers convert their data into the plain value types (`ResolvedSprite`, `TileDrawInfo`, `CameraView`) before submitting. In this codebase the callers are `GameplayState`, `PauseState` and `UISystem`.

| Directory | Contents |
|---|---|
| `engine/include/engine/render/` | `RenderSystem`, `IRenderer` (+ `RenderAnchor`), `SFMLRenderer`, `RenderLayer`, `ResolvedSprite`, `TileDrawInfo`, `CameraView` |
| `engine/include/engine/render/atlases/` | `Atlas` (+ `SpriteRegion`), `TileAtlas` |
| `engine/src/render/` | `RenderSystem.cpp`, `SFMLRenderer.cpp`, `atlases/Atlas.cpp`, `atlases/TileAtlas.cpp` |

## 2. Build Structure

- **CMake project:** `PokemonProject` (root). This module is part of the `engine` static library (`engine/CMakeLists.txt:21-24`).
- **Translation units:** `RenderSystem.cpp`, `SFMLRenderer.cpp`, `Atlas.cpp`, `TileAtlas.cpp`.
- **Depends on (engine):**
  - engine-assets: `ComponentAssetRepository<RenderAssetMetadata>`, `AssetError`
  - engine-core: `EngineConfig`, for window size, title and frame cap (`SFMLRenderer.h:10`)
  - engine-support: `Logger`, `Result`, `ENGINE_ASSERT`, `RendererInitException`, `AssetLoadException`
- **External:** SFML Graphics and Window. SFML types appear in the public API: `sf::Event`, `sf::Color`, `sf::Font`, `sf::Text`, `sf::IntRect`.
- **Used by:**
  - engine: `Application` (owns it and pumps its events), `StateMachine::Render` (begin and end of frame)
  - game: `GameplayState::Render`, `PauseState::Render`, `UISystem` (panels, dialogue)

## 3. Important Classes

| Type | Kind | Role |
|---|---|---|
| `RenderSystem` | class | Frame-scoped draw queue plus a debug queue, a persistent camera, tile resolution, three-pass drawing. Also forwards `pollEvent`/`isOpen` from the backend so `Application` can pump window events. `engine/include/engine/render/RenderSystem.h:24-100` | *Changed in S05:* adds `viewportSize()`, forwarded from the backend, for UI layout.
| `RenderSystem::Renderable` | private struct | `{layer, z, screenSpace, variant<SpriteDraw, RectDraw, TextDraw>}`, one queued draw. `RenderSystem.h:78-84` |
| `IRenderer` | interface | Backend primitives: `clear`, `beginWorldView`, `setDefaultView`, `drawEntity`, `drawDebugRect`, `drawRect`, `drawText`, `present`, `isOpen`, `pollEvent`. `engine/include/engine/render/IRenderer.h:16-34` | *Changed in S05:* adds `viewportSize()` (screen-space size: the default view's size).
| `SFMLRenderer` | class | SFML implementation. Owns `sf::RenderWindow` and a texture cache keyed by path, with a magenta/black placeholder for failed loads. `engine/include/engine/render/SFMLRenderer.h:17-51` |
| `Atlas` | base class | Loads one spritesheet texture at construction (throws if missing). Provides `regionFromRepository` (lookup returns `Result<SpriteRegion, AssetError>`). `engine/include/engine/render/atlases/Atlas.h:29-70` |
| `TileAtlas` | class | An `Atlas` bound to the `Render` repository. `getTileSprite(name)`. `engine/include/engine/render/atlases/TileAtlas.h:8-23` |
| `ResolvedSprite` | value struct | Everything needed to draw one sprite: texture path, source rect, scale, world position. `engine/include/engine/render/ResolvedSprite.h:9-16` |
| `TileDrawInfo` | value struct | Tile frame name, scale, layer, z. `engine/include/engine/render/TileDrawInfo.h:8-13` |
| `CameraView` | value struct | World-space centre and view size. The only camera type the renderer knows. `engine/include/engine/render/CameraView.h:9-14` |
| `RenderLayer` | enum | Draw-order buckets: `Background` < `Terrain` < `GroundDecoration` < `Characters` < `Projectiles` < `ForegroundEffects` < `ScreenOverlay` < `UI`. `engine/include/engine/render/RenderLayer.h:3-12` |

## 4. Class Relationships

```mermaid
classDiagram
    namespace EngineRender {
        class RenderSystem {
            -unique_ptr~IRenderer~ renderer_
            -TileAtlas tileAtlas_
            -string tileTexturePath_
            -int tileSize_
            -CameraView currentCamera_
            -vector~Renderable~ queue_
            -vector~DebugRectDraw~ debugQueue_
            -unordered_set~string~ warnedMissingTiles_
            +beginFrame()
            +SetCameraView(CameraView)
            +submit(layer, z, ResolvedSprite, RenderAnchor)
            +submitTile(gridX, gridY, TileDrawInfo)
            +submitRect(layer, z, x, y, w, h, color, screenSpace)
            +submitText(layer, z, Font, text, x, y, size, color, screenSpace)
            +submitDebugRect(x, y, w, h)
            +endFrame()
            +pollEvent() optional~Event~
            +isOpen() bool
        }
        class Renderable {
            <<struct>>
            +RenderLayer layer
            +float z
            +bool screenSpace
            +variant payload
        }
        class SpriteDraw {
            <<struct>>
        }
        class RectDraw {
            <<struct>>
        }
        class TextDraw {
            <<struct>>
            +sf_Text text
        }
        class IRenderer {
            <<interface>>
            +clear()*
            +beginWorldView(CameraView)*
            +setDefaultView()*
            +drawEntity(ResolvedSprite, RenderAnchor)*
            +drawDebugRect(x, y, w, h)*
            +drawRect(x, y, w, h, color, screenSpace)*
            +drawText(sf_Text)*
            +present()*
            +isOpen() bool*
            +pollEvent() optional~Event~*
        }
        class SFMLRenderer {
            -unique_ptr~RenderWindow~ window_
            -unordered_map~string, TexturePtr~ textureCache_
            -unique_ptr~Texture~ missingTexture_
            -unordered_set~string~ warnedMissingTextures_
            -getOrLoadTexture(path) Texture
            -buildMissingTexture()
        }
        class Atlas {
            -unique_ptr~Texture~ texture_
            +texture() Texture
            #regionFromRepository(repo, key, label) Result
        }
        class TileAtlas {
            -const ComponentAssetRepository& renderRepository_
            +getTileSprite(name) Result
        }
        class SpriteRegion {
            <<struct>>
            +IntRect subrect
            +Vector2f tile_size
            +Texture_ptr texture
            +int sourceTileSize
        }
        class ResolvedSprite {
            <<struct>>
        }
        class TileDrawInfo {
            <<struct>>
        }
        class CameraView {
            <<struct>>
        }
    }
    namespace Engine {
        class Application
        class StateMachine
        class ComponentAssetRepository~RenderAssetMetadata~
        class EngineConfig
    }
    namespace Game {
        class GameplayState
        class PauseState
        class UISystem
    }

    RenderSystem "1" *-- "1" IRenderer : renderer_ (unique_ptr)
    RenderSystem "1" *-- "1" TileAtlas : tileAtlas_
    RenderSystem "1" *-- "1" CameraView : currentCamera_
    RenderSystem "1" *-- "0..*" Renderable : queue_
    Renderable "1" *-- "1" SpriteDraw : one of
    Renderable "1" *-- "1" RectDraw : one of
    Renderable "1" *-- "1" TextDraw : one of
    SpriteDraw "1" *-- "1" ResolvedSprite
    IRenderer <|.. SFMLRenderer
    Atlas <|-- TileAtlas
    TileAtlas --> ComponentAssetRepository : const ref
    TileAtlas ..> SpriteRegion : returns
    RenderSystem ..> TileDrawInfo : submitTile param
    SFMLRenderer ..> EngineConfig : ctor
    Application "1" *-- "1" RenderSystem : renderSystem_ (unique_ptr)
    Application ..> SFMLRenderer : creates
    StateMachine ..> RenderSystem : beginFrame / endFrame
    GameplayState ..> RenderSystem : SetCameraView, submit, submitTile, submitText, submitDebugRect
    PauseState ..> RenderSystem : submitRect
    UISystem ..> RenderSystem : submitRect, submitText
```

Evidence for the game call sites:
- `src/game/state/GameplayState.cpp:154, 165, 183, 187, 195`
- `src/game/state/PauseState.cpp:78`
- `include/game/ui/UISystem.h:39, 51, 65, 80, 90, 97`

`TexturePtr` is shorthand for `std::unique_ptr<sf::Texture>` (`SFMLRenderer.h:38`).

## 5. Ownership Model

```mermaid
flowchart TD
    APP[Application]
    RS[RenderSystem]
    SFR["SFMLRenderer (as IRenderer)"]
    WIN[sf::RenderWindow]
    CACHE["texture cache<br/>path → sf::Texture"]
    MISS["missing-texture placeholder"]
    ATLAS[TileAtlas]
    ATEX["tile sheet sf::Texture<br/>(atlas copy)"]
    REPO["Render repository<br/>(engine-assets)"]
    Q["queue_: Renderables<br/>(frame-scoped)"]
    TXT["sf::Text in TextDraw"]
    FONT["sf::Font<br/>(GameplayState::font_ or UIFont static cache)"]
    SPR["sf::Sprite (temporary in drawEntity)"]

    APP -->|unique_ptr: owns| RS
    RS -->|unique_ptr: owns| SFR
    SFR -->|unique_ptr: owns| WIN
    SFR -->|"unique_ptr per entry: owns"| CACHE
    SFR -->|"unique_ptr: owns (lazy)"| MISS
    RS -->|value: owns| ATLAS
    ATLAS -->|unique_ptr: owns| ATEX
    ATLAS -.->|const ref: non-owning| REPO
    RS -->|value: owns| Q
    Q -->|value: owns| TXT
    TXT -.->|"ptr inside sf::Text: non-owning"| FONT
    SPR -.->|"ref inside sf::Sprite: non-owning"| CACHE
```

### Ownership decisions

- **The backend is owned through the interface.** `RenderSystem` takes `std::unique_ptr<IRenderer>` in its constructor and asserts it's non-null (`engine/src/render/RenderSystem.cpp:7-22`). `Application` creates the `SFMLRenderer` and moves it in (`engine/src/core/Application.cpp:20-24`). Nothing else holds the renderer.
- **Each texture is its own heap object in the cache.** The cache maps path → `unique_ptr<sf::Texture>`, so cached texture addresses survive rehashing. `sf::Sprite` objects are temporaries created per draw that reference the cached texture (`SFMLRenderer.cpp:116-134`). A failed path is cached as a **copy** of the placeholder (`SFMLRenderer.cpp:107`), so the failed disk read isn't retried.
- **Queued text borrows its font.** `submitText` builds an `sf::Text` immediately. The text holds a pointer to the caller's `sf::Font`, so the font must stay alive at least until `endFrame()` of the same frame. Current callers satisfy this: `GameplayState::font_` is a member, and `UIFont::GetShared` returns fonts from a function-local static cache (`include/game/ui/UIFont.h:10-22`). The `queue_` isn't cleared at `endFrame()`, only at the next `beginFrame()`, so last frame's `sf::Text` objects keep their font pointers between frames. They are never used then.
- **`TileAtlas` borrows the `Render` repository.** It holds a `const&` into `AssetDatabase` (`TileAtlas.h:22`). This is safe because `Application` declares `assets_` before `renderSystem_` (see [engine-core §5](engine-core.md#5-ownership-model)).
- **Destruction order inside the backend is safe.** `SFMLRenderer` declares `window_` first (`SFMLRenderer.h:35-50`), so the cache and placeholder textures are destroyed before the window. Inside `RenderSystem`, `renderer_` is declared first (`RenderSystem.h:91-92`), so the atlas texture is also destroyed before the window.

## 6. Lifecycle

### 6.1 Construction and teardown

```mermaid
flowchart TD
    A["Application ctor: make_unique#lt;SFMLRenderer#gt;(config_)"]
    B["SFMLRenderer: create sf::RenderWindow(width, height, title)<br/>not open → throw RendererInitException<br/>setFramerateLimit(frameRateLimit)"]
    C["RenderSystem(renderer, renderRepository, tileSheetPath, tileSize)<br/>assert renderer != null"]
    D["TileAtlas → Atlas: load tile sheet texture<br/>fail → throw AssetLoadException"]
    E["operational: one beginFrame/endFrame pair per frame"]
    F["~Application destroys renderSystem_<br/>(before states_ and assets_)"]
    G["~RenderSystem: queues, atlas texture, then ~SFMLRenderer:<br/>textures, then window (closes)"]
    X["exception → main: LOG_FATAL, exit 1"]

    A --> B --> C --> D --> E --> F --> G
    B -.-> X
    D -.-> X
```

The window is created and opened **before** the tile sheet is validated. A missing tile sheet therefore briefly shows a window before the process exits.

### 6.2 One frame

```mermaid
flowchart TD
    F0["StateMachine::Render → renderSystem.beginFrame()<br/>clear queue_ and debugQueue_ (camera kept)"]
    F1["states render bottom-up and submit:<br/>SetCameraView · submit · submitTile · submitRect · submitText · submitDebugRect"]
    F2["submitTile: TileAtlas lookup by frame name<br/>miss → log once per name, skip"]
    F3["StateMachine::Render → renderSystem.endFrame()"]
    F4["renderer.clear(black)"]
    F5["stable_sort queue_ by (layer, z)"]
    F6["pass 1: beginWorldView(currentCamera_)<br/>draw every non-screen-space item"]
    F7["pass 2: draw debug rects (world space)"]
    F8["pass 3: setDefaultView()<br/>draw every screen-space item"]
    F9["present()"]

    F0 --> F1 --> F3 --> F4 --> F5 --> F6 --> F7 --> F8 --> F9
    F1 --> F2
```

- **Ordering:**
  - Within each pass, items are drawn in `(layer, z)` order. Ties keep submission order (`std::stable_sort`, `RenderSystem.cpp:93-97`).
  - Screen-space items are always drawn after world-space items and debug rects, whatever their layer.
  - Debug rects are drawn after all world items, unsorted.
- **Depth and anchors:**
  - The game's characters and objects use `z = bottom of collision box` (or `y`), which gives a top-down "lower on screen draws on top" order (`src/game/state/GameplayState.cpp:176-187`).
  - Tiles use their static `z` with `RenderAnchor::TopLeft`. Entities use `RenderAnchor::CenterBottom` (`SFMLRenderer.cpp:128-130`).
- **The camera persists.** `currentCamera_` survives `beginFrame()`. If no state calls `SetCameraView` in a frame, the previous camera is reused. Before the first call it is a zero-size view.

### 6.3 Texture cache

```mermaid
flowchart LR
    T0["drawEntity(sprite)"] --> T1{"path in cache?"}
    T1 -->|yes| T5["draw with cached texture"]
    T1 -->|no| T2{"loadFromFile ok?"}
    T2 -->|yes| T3["cache texture"] --> T5
    T2 -->|no| T4["log once; build placeholder if needed;<br/>cache a copy under the path"] --> T5
```

Textures load lazily on first draw and stay cached until the renderer is destroyed. There is no eviction.

## 7. Other Architectural Considerations

### Design decisions and tradeoffs

| Decision | Benefit | Cost / tradeoff |
|---|---|---|
| Retained per-frame queue with a `(layer, z)` sort | Callers submit in any order. Overlays and depth sorting come for free. States don't need to know about each other | A `stable_sort` of every renderable every frame. Payloads contain `std::string` and `sf::Text`, so sorting moves non-trivial objects |
| Backend behind `IRenderer` | `RenderSystem` logic is independent of SFML drawing calls | Leaky: `IRenderer` and `RenderSystem` still expose `sf::Event`, `sf::Color`, `sf::Text`, `sf::Font`. Swapping the backend would change the public API |
| Renderer resolves textures by **path string** (`ResolvedSprite::texturePath`) | The ECS and metadata stay free of texture handles. Loading is lazy | A string copy per submitted sprite and tile, plus a hash lookup by path per draw |
| `submitTile` resolves through `TileAtlas` inside the renderer | The game passes a tile **name**. Atlas lookup stays engine-side | A hash lookup and a `Result` per tile per frame. All tiles use **one** sheet (`config.tileSheetPath`), and the metadata's own `texture` field is ignored for tiles (`RenderSystem.cpp:64-65`) |
| Recoverable content errors (missing texture or tile) degrade visually, logged once | A bad reference doesn't end the session | Errors are easy to miss in logs. The magenta placeholder is the main signal |
| Mandatory resources (window, tile sheet) throw at construction | Fail fast at a single boundary in `main` | No retry or fallback window |

### Observed behaviour and risks

- **The tile sheet is loaded twice.** `Atlas` loads it into its own `texture_` at startup (`Atlas.cpp:8-16`). That texture is never read: `getTileTexture()`/`texture()` have no callers, and `SpriteRegion::texture`/`tile_size` are never read. The actual tile draws go through `SFMLRenderer::getOrLoadTexture(tileTexturePath_)`, which loads the same file again into the cache on the first tile draw. The atlas load effectively acts only as a startup existence check.
- **No visibility culling.** `GameplayState::Render` submits every tile of the map and every sprite entity each frame (`src/game/state/GameplayState.cpp:158-188`). The renderer queues, sorts and draws all of them, and the view does the clipping.
- **`drawDebugRect` draws two of its four configured rings.** The loop bound is `std::size(kMargins) - 2` (`SFMLRenderer.cpp:147`). It is called only under `ENGINE_DEBUG` (`GameplayState.cpp:182-184`).
- **`IRenderer::drawRect`'s `screenSpace` parameter is ignored by `SFMLRenderer`** (`SFMLRenderer.cpp:159-160`). Screen space is handled by `RenderSystem` switching views between passes.
- **The header and the implementation disagree about clearing.** The comment says `endFrame` "clears the queue" (`RenderSystem.h:56`). The implementation clears in `beginFrame` instead (`RenderSystem.cpp:24-28`).
- **Stale comments:**
  - `ResolvedSprite.h:5-8` and `RenderSystem.cpp:104` still describe the `drawEntity(ResolvedSprite)` signature change as pending. It is done.
  - `RenderSystem.cpp:13-15` and `SFMLRenderer.cpp:21` refer to the deleted `Game` class.
- **The render thread is the main thread.** SFML drawing happens on the thread that runs `Application::Run`, the same one that created the window.

## 8. Source References

| Topic | Location |
|---|---|
| Front-end API and queue types | `engine/include/engine/render/RenderSystem.h:24-100` |
| Construction, submits | `engine/src/render/RenderSystem.cpp:7-87` |
| Sort and three-pass draw | `engine/src/render/RenderSystem.cpp:89-124` |
| Backend contract | `engine/include/engine/render/IRenderer.h:10-34` |
| Window creation, frame cap | `engine/src/render/SFMLRenderer.cpp:7-30` |
| Texture cache and placeholder | `engine/src/render/SFMLRenderer.cpp:59-114` |
| Sprite anchoring | `engine/src/render/SFMLRenderer.cpp:116-134` |
| Atlas lookup | `engine/include/engine/render/atlases/Atlas.h:46-66`, `engine/src/render/atlases/TileAtlas.cpp:11-15` |
| Value types | `engine/include/engine/render/{ResolvedSprite,TileDrawInfo,CameraView,RenderLayer}.h` |
| Owner and wiring | `engine/src/core/Application.cpp:20-24`, `engine/include/engine/state/StateMachine.h:49-68` |
| Game submitters | `src/game/state/GameplayState.cpp:145-197`, `src/game/state/PauseState.cpp:78`, `include/game/ui/UISystem.h` |

## 9. Unknowns and Limitations

- **Frame cost** wasn't measured. The per-frame work described above (sort, per-tile lookups, no culling) is a structural observation.
- **Whether the atlas's own texture is meant to become the tile draw source** isn't stated. That would remove the duplicate load. Today the code keeps both.
- **Fonts and text layout** for menus and dialogue (`UISystem`, `UIFont`) are documented in [game-states-ui](game-states-ui.md).
