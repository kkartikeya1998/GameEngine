# engine-render

Folders: `engine/include/engine/render` (with `atlases/`), `engine/include/engine/resources`,
`engine/src/render`, `engine/src/resources`.

## 1. Overview

States submit draw requests to `RenderSystem` during `render`. It turns each into a plain draw command with a 64-bit
sort key, culls world sprites outside the camera, sorts once in `endFrame` and hands the commands to an `IRenderer`
backend. The game's backend is `SFMLRenderer`, which is engine-private (`engine/src`) and also owns the window;
`Application` gets it from `makeSfmlRenderer` (R15). Tests run `Application` on `HeadlessRenderer` (engine test support).
Textures and fonts are owned by `ResourceCache` and referred to by small value handles everywhere else. The public
render API has no SFML types.

## 2. Important types

| Type | Role |
|---|---|
| `RenderSystem` | `beginFrame`, `setCameraView`, `cameraView` (the one set last), `submit` (sprite, with its `flash`; of the world, or with `screenSpace` of the screen, never culled), `submitTile`, `submitRect`, `submitRing` (between two circles: a disc, a line, or all beyond a circle; group_battle G08), `submitText` (with a `TextOutline` if asked for), `submitDebugRect`, `endFrame`, `lastFrameStats`, `viewportSize`, `textWidth(font, text, size)` (the cache's measurement). |
| `IRenderer` | Backend interface: `clear`, `beginWorldView`, `setDefaultView`, `drawSprite`, `drawRect`, `drawRing`, `drawDebugRect`, `drawText`, `present`, `isOpen`, `viewportSize`, `pollEvent`. |
| `SFMLRenderer` | The SFML backend. Opens the window, translates SFML events to `WindowEvent`, draws with textures and fonts from the cache's storage. Builds a flash fragment shader from a string after the window opens (D67): a sprite with `flash > 0` is drawn with it (texel rgb mixed towards its `flashColor`, alpha kept). Without shader support, or if it doesn't compile, one WARN and flashed sprites are drawn plain. |
| `ResourceCache` | `texture(reference)` / `font(reference)` → handle. Loads each file once (keyed by reference and by resolved path); a failed load is a placeholder + one ERROR. `textWidth(font, text, size)`: how wide one line is drawn (the farthest glyph advance; 0 for an invalid handle or the placeholder font), also through `RenderSystem::textWidth`, for UI that wraps text. |
| `TextureHandle`, `FontHandle` | `{uint32_t id}`; id 0 is invalid. Index + 1 into the cache's slots. |
| `ResourceStorage` | Engine-private SFML storage behind the cache (`engine/src/resources`). |
| `SortKey` | `make(pass, layer, z, texture)`: bits 63–62 pass, 61–56 layer, 55–24 ordered z, 23–0 texture id. |
| `DrawPass`, `RenderLayer` | Pass `World`, `Debug`, `Screen`; layers `Background` … `UI`. |
| `SpriteDraw`, `RingDraw`, `ResolvedSprite`, `ResolvedText` | Plain draw data. A `ResolvedSprite` may carry a handle or only a texture path. `x`, `y` are where its anchor is drawn: the caller folds in anything that moves the drawing, such as a clip's `SpriteFrameComponent::offset` × `renderScale` (H02; the game's `GameplayRenderer`), and passes the depth separately. `flash` (0–1, default 0, E07) is how far a sprite is drawn in its `flashColor` (white by default, wild_pokemon WP09); `submit` clamps it into the `SpriteDraw`. `stretchX` (times its width, default 1), `rotation` (degrees, clockwise) and `mirrored` are applied in this order around `pivot`, a world point; `SpriteDraw::placement` is its rectangle before that, `bounds` what it covers after, which culling uses. A `ResolvedText` has a `TextOutline` (`thickness` in px, 0 for none, and `color`): a line around the letters that moves nothing and isn't part of `textWidth`; and `stretchX`, times its width, which `textWidth` leaves out too (effect_improvements EI04). |
| `TileDrawInfo` | What `submitTile` draws at a grid cell: a `TextureHandle`, the rectangle in it, scale, layer and z. |
| `Culling` | `hasView`, `viewRect`, `visibleTiles` (the tile range a camera sees, plus a margin). |
| `CameraView` | Centre and size of the world view. A non-positive size means "no camera": nothing is culled. `windowToWorld(pixel, windowSize, view)` (same header) gives the world point under a window pixel, as `SFMLRenderer::beginWorldView` maps it (the view fills the window and stretches). |

## 3. Class relationships

```mermaid
classDiagram
    class RenderSystem {
        +beginFrame()
        +setCameraView(CameraView)
        +cameraView() CameraView
        +submit(RenderLayer, float, ResolvedSprite, RenderAnchor)
        +submitTile(int, int, TileDrawInfo)
        +submitRect(...)
        +submitRing(...)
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
    class IAssetResolver
    class TextureHandle {
        +uint32_t id
    }

    IRenderer <|.. SFMLRenderer
    RenderSystem "1" *-- "1" IRenderer : unique_ptr
    RenderSystem --> ResourceCache : reference
    ResourceCache ..> TextureHandle : hands out
    SFMLRenderer --> ResourceCache : reference, reads storage
    ResourceCache "1" *-- "1" ResourceStorage : unique_ptr
    ResourceCache --> IAssetResolver : const reference
```

## 4. Ownership and lifetime

- `Application` owns the `ResourceCache` (declared after the asset database, whose resolver it uses, and before the
  renderer) and the `RenderSystem` (by `unique_ptr`). The `RenderSystem` owns the backend.
- The cache owns every texture and font for its whole life; it never unloads. Handles are plain values: components,
  draw commands and states hold handles or reference strings, never textures.
- Draw payloads (`sprites_`, `rects_`, `texts_`) live only for one frame: `beginFrame` clears them.

## 5. Runtime flow

```mermaid
flowchart TD
    A["StateMachine::render calls RenderSystem::beginFrame (clears the queues and frame stats)"] --> B["state render: setCameraView, submitTile per visible tile, submit per sprite, submitText, submitRect"]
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
  Within one pass, layer and z, untextured draws come first, then draws grouped by texture. Gameplay uses an
  entity's y plus its sprite's sort offset as z, so lower entities draw over higher ones.
- **Culling.** `RenderSystem::submit` drops world sprites whose bounds miss the camera view grown by one tile.
  `GameplayRenderer` additionally submits only the tiles `Culling::visibleTiles` returns. Text and rects are not culled.
- **Stats.** Each frame counts submitted and culled draws; the stats are logged at DEBUG at most every 5 s
  (`RenderSystem: N draws submitted, M culled`).
- **Missing resources.** A texture or font that fails to load becomes a placeholder handle, with one ERROR at the
  first use; the reference is never retried. Content textures are checked at load time
  ([engine-assets](engine-assets.md)), so this is for references built in code.

## 6. Notes and risks

- `SFMLRenderer::drawRing` draws a polygon of 96 sides; its corners are on the circles, so its sides lie a little inside them.
- `SFMLRenderer::drawRect` ignores its `screenSpace` argument; `RenderSystem` switches views between passes instead.
- Rendering runs on the main thread, the one that created the window.
- The engine has no tileset or map: the game looks each tile image up in the `ResourceCache` and passes the handle.
  `submitTile` asserts that the handle is valid (a placeholder is).

## 7. Source references

| Topic | File |
|---|---|
| Submit, cull, sort, draw | `engine/src/render/RenderSystem.cpp` |
| Key layout | `engine/include/engine/render/SortKey.h` |
| Tile range | `engine/include/engine/render/Culling.h` |
| Handles and placeholders | `engine/include/engine/resources/ResourceCache.h`, `engine/src/resources/ResourceCache.cpp` |
| Backend | `engine/src/render/SFMLRenderer.h`, `engine/src/render/SFMLRenderer.cpp` |
