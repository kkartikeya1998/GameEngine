# engine-render

Folders: `engine/include/engine/render` (with `atlases/`), `engine/include/engine/resources`,
`engine/src/render`, `engine/src/resources`.

## 1. Overview

States submit draw requests to `RenderSystem` during `Render`. It turns each into a plain draw command with a 64-bit
sort key, culls world sprites outside the camera, sorts once in `endFrame` and hands the commands to an `IRenderer`
backend. The only backend is `SFMLRenderer`, which is engine-private (`engine/src`) and also owns the window.
Textures and fonts are owned by `ResourceCache` and referred to by small value handles everywhere else. The public
render API has no SFML types.

## 2. Important types

| Type | Role |
|---|---|
| `RenderSystem` | `beginFrame`, `SetCameraView`, `submit` (sprite), `submitTile`, `submitRect`, `submitText`, `submitDebugRect`, `endFrame`, `lastFrameStats`. |
| `IRenderer` | Backend interface: `clear`, `beginWorldView`, `setDefaultView`, `drawSprite`, `drawRect`, `drawDebugRect`, `drawText`, `present`, `isOpen`, `viewportSize`, `pollEvent`. |
| `SFMLRenderer` | The SFML backend. Opens the window, translates SFML events to `WindowEvent`, draws with textures and fonts from the cache's storage. |
| `ResourceCache` | `texture(reference)` / `font(reference)` → handle. Loads each file once (keyed by reference and by resolved path); a failed load is a placeholder + one ERROR. |
| `TextureHandle`, `FontHandle` | `{uint32_t id}`; id 0 is invalid. Index + 1 into the cache's slots. |
| `ResourceStorage` | Engine-private SFML storage behind the cache (`engine/src/resources`). |
| `SortKey` | `make(pass, layer, z, texture)`: bits 63–62 pass, 61–56 layer, 55–24 ordered z, 23–0 texture id. |
| `DrawPass`, `RenderLayer` | Pass `World`, `Debug`, `Screen`; layers `Background` … `UI`. |
| `SpriteDraw`, `ResolvedSprite`, `ResolvedText`, `TileDrawInfo` | Plain draw data. A `ResolvedSprite` may carry a handle or only a texture path. |
| `Culling` | `hasView`, `viewRect`, `visibleTiles` (the tile range a camera sees, plus a margin). |
| `TileAtlas` (`Atlas`) | Looks tile sprites up in the `Render` repository and holds the tile sheet's handle. Optional: built only when the game sets a tile sheet. |
| `CameraView` | Centre and size of the world view. A non-positive size means "no camera": nothing is culled. |

## 3. Class relationships

```mermaid
classDiagram
    class RenderSystem {
        +beginFrame()
        +SetCameraView(CameraView)
        +submit(RenderLayer, float, ResolvedSprite, RenderAnchor)
        +submitTile(int, int, TileDrawInfo)
        +submitRect(...)
        +submitText(...)
        +endFrame()
        -commands_ vector~DrawCommand~
        -sprites_ vector~SpriteDraw~
        -texts_ vector~ResolvedText~
    }
    class IRenderer {
        <<interface>>
        +clear()*
        +beginWorldView(CameraView)*
        +setDefaultView()*
        +drawSprite(SpriteDraw)*
        +drawText(ResolvedText)*
        +present()*
        +pollEvent() optional~WindowEvent~*
    }
    class SFMLRenderer
    class ResourceCache {
        +texture(string_view) TextureHandle
        +font(string_view) FontHandle
        +storage() ResourceStorage
        -resolver_ IAssetResolver
        -storage_ unique_ptr~ResourceStorage~
    }
    class ResourceStorage
    class TileAtlas
    class Atlas {
        +texture() TextureHandle
    }
    class ComponentAssetRepository~RenderAssetMetadata~
    class IAssetResolver
    class TextureHandle {
        +uint32_t id
    }

    IRenderer <|.. SFMLRenderer
    Atlas <|-- TileAtlas
    RenderSystem "1" *-- "1" IRenderer : unique_ptr
    RenderSystem "1" *-- "0..1" TileAtlas
    RenderSystem --> ResourceCache : reference
    TileAtlas --> ComponentAssetRepository~RenderAssetMetadata~ : const reference
    Atlas ..> TextureHandle : holds
    SFMLRenderer --> ResourceCache : reference, reads storage
    ResourceCache "1" *-- "1" ResourceStorage : unique_ptr
    ResourceCache --> IAssetResolver : const reference
```

## 4. Ownership and lifetime

- `Application` owns the `ResourceCache` (declared after the asset database, whose resolver it uses, and before the
  renderer) and the `RenderSystem` (by `unique_ptr`). The `RenderSystem` owns the backend and the tile atlas
  (`std::optional<TileAtlas>`, empty when there is no tile sheet).
- The cache owns every texture and font for its whole life; it never unloads. Handles are plain values: components,
  draw commands and states hold handles or reference strings, never textures.
- Draw payloads (`sprites_`, `rects_`, `texts_`) live only for one frame: `beginFrame` clears them.

## 5. Runtime flow

```mermaid
flowchart TD
    A["StateMachine::Render calls RenderSystem::beginFrame (clears the queues and frame stats)"] --> B["state Render: SetCameraView, submitTile per visible tile, submit per sprite, submitText, submitRect"]
    B --> C{"submit: sprite has a TextureHandle?"}
    C -- "no" --> D["ResourceCache::texture(texturePath): cached handle, or load once"]
    C -- "yes" --> E["SpriteDraw"]
    D --> E
    E --> F{"camera set and bounds outside the view plus one tile?"}
    F -- "yes" --> G["culled (counted)"]
    F -- "no" --> H["push DrawCommand with SortKey::make(World, layer, z, texture id)"]
    H --> I["endFrame: renderer clear, stable_sort by key"]
    I --> J["beginWorldView(camera), draw World and Debug commands"]
    J --> K["setDefaultView at the first Screen command, draw the rest"]
    K --> L["present"]
```

- **Order.** Commands sort by (pass, layer, z, texture) and keep submission order on equal keys (`stable_sort`).
  Within one pass, layer and z, untextured draws come first, then draws grouped by texture. Gameplay uses the bottom
  of an entity's collision box (or its y) as z, so lower entities draw over higher ones.
- **Culling.** `RenderSystem::submit` drops world sprites whose bounds miss the camera view grown by one tile.
  `GameplayState` additionally submits only the tiles `Culling::visibleTiles` returns. Text and rects are not culled.
- **Stats.** Each frame counts submitted and culled draws; the stats are logged at DEBUG at most every 5 s
  (`RenderSystem: N draws submitted, M culled`).
- **Missing resources.** A texture or font that fails to load becomes a placeholder handle, with one ERROR at the
  first use; the reference is never retried. Content textures are checked at load time
  ([engine-assets](engine-assets.md)), so this is for references built in code.

## 6. Notes and risks

- `SFMLRenderer::drawRect` ignores its `screenSpace` argument; `RenderSystem` switches views between passes instead.
- Rendering runs on the main thread, the one that created the window.
- The tile sheet path comes from `EngineConfig::tileSheetPath` (the RPG sets it from its manifest). It is optional: an
  empty path builds no atlas, and `submitTile` then draws nothing and logs one ERROR. A game with no grid tiles (Flappy)
  leaves it empty. A path that is set but doesn't load still throws `AssetLoadException` at startup (`Atlas`).

## 7. Source references

| Topic | File |
|---|---|
| Submit, cull, sort, draw | `engine/src/render/RenderSystem.cpp` |
| Key layout | `engine/include/engine/render/SortKey.h` |
| Tile range | `engine/include/engine/render/Culling.h` |
| Handles and placeholders | `engine/include/engine/resources/ResourceCache.h`, `engine/src/resources/ResourceCache.cpp` |
| Backend | `engine/src/render/SFMLRenderer.h`, `engine/src/render/SFMLRenderer.cpp` |
