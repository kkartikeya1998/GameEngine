# engine-assets

Folders: `engine/include/engine/assets` (with `metadata/`, `repositories/`, `source/`), `engine/src/assets`.

## 1. Overview

`AssetDatabase` holds the content resources (JSON), one read-only repository per metadata type. It is filled once at
startup: the kinds are registered, their files are loaded, and `finalize()` parses, validates and links everything, failing
with one exception that lists every content error. Afterwards it is immutable, so `const T*` and `AssetHandle<T>`
values stay valid for its whole life. Asset references in content (`assets://...`) are resolved by an
`IAssetResolver` under one asset root.

## 2. Important types

| Type | Role |
|---|---|
| `AssetDatabase` | `registerSection<T>`, `registerFiles<T>`, `loadFolder`, `loadFile`, `finalize`, then `find<T>`, `handle<T>`, `get<T>`, `idOf<T>(handle)` (the id back from a handle), `repository<T>`, `resolver()`. |
| `ComponentAssetRepository<T>` | Entries in id order in a vector plus an id → index map; built by `finalize` from parsed entries. |
| `IAssetRepository` | Empty type-erased base; the database maps `typeid(T)` to a repository and casts back in `repository<T>()`. |
| `AssetHandle<T>` | A typed index into the repository of `T`; invalid when the id was unknown. |
| `ValidationContext` | Given to validators: `error`, `errorAt(path, message)`, `require<T>(id, field)` (the link check, returns a handle), `unknownReference`. Messages come out as `file:id: Section: message`, or `file: path: message` for an entry that is its own file. |
| `AssetLookup` | What validators see of the other sections during `finalize`: the ids and the index each will get. |
| `IMetadataSource`, `JsonMetadataSource` | Load a file into JSON as a `Result<json, AssetError>` (never throws). |
| `IAssetResolver`, `FileSystemAssetResolver` | `resolve(reference)` → path under the root; `check(reference)` rejects a reference that leaves the root or names no file; `resolveChecked` throws that for parsers. |
| `JsonReader` | Strict access to one JSON object: `required<T>`, `optional`, `object`, `child`, `forEachObject`, `contains`, `vec2`, `numbers` (min to max numbers, e.g. `[x, y]` or `[x, y, z]`), `range`, `rect`, `oneOf`, then `finish()`, which reports keys nobody read. Collects every problem as `<path>: <message>`. Used by `registerFiles` kinds, `ComponentRegistry` and `PrefabLibrary` ([engine-ecs](engine-ecs.md)). |
| `Sheet` | `sheets/<id>.sheet.json`: one image, its pixels per tile and scale, and named frames. |
| `AnimationSet` | `animations/<id>.anim.json`: named clips with their scale. Both layouts (`rows8`, `strips`) and copies become the same `Clip`: `frameCount`, `duration(frame)`, `frameRect(direction, frame)`, `offsetOf(frame)` (the clip's `offset` plus the frame's entry of `frameOffsets`, image px, +y down, the same in every direction; H02), `startOf(frame)` and `frameAt(progress)` (where a frame starts as a share of the clip's total duration, and the frame whose share contains a 0..1 progress, for a driven clip; `frameAt(startOf(k))` is k; H05). A copy keeps its source's offsets. A `frameOffsets` list that doesn't have one entry per frame is a load error. |
| `Rows8` | The direction order of the `rows8` layout: `rowFor(direction)`, clockwise from down. |
| `imageScale(pixelsPerTile, tileSize)` | World pixels per image pixel, for sheets, animation sets and the game's tilesets. |
| `findAssetFiles(folder, suffix)` | The files of one kind with the id each path gives (`props/tree_medium`), in id order. Skips names starting with `_`. |
| `AssetError`, `AssetLoadException` | A recoverable lookup failure (`Result`), and the fatal startup failure. |

## 3. Class relationships

```mermaid
classDiagram
    class AssetDatabase {
        +registerSection~T~(name, parser, validator)
        +registerFiles~T~(name, folder, suffix, read, validator)
        +loadFile(path, IMetadataSource)
        +loadFolder(path, IMetadataSource)
        +finalize()
        +find~T~(id) T_ptr
        +handle~T~(id) AssetHandle~T~
        +get~T~(AssetHandle~T~) T
        +resolver() IAssetResolver
        -sections_ unordered_map~string, Section~
        -repositories_ unordered_map~type_index, unique_ptr~
        -resolver_ unique_ptr~IAssetResolver~
    }
    class IAssetRepository {
        <<interface>>
    }
    class ComponentAssetRepository~T~ {
        +find(string) T_ptr
        +handle(string) AssetHandle~T~
        +get(AssetHandle~T~) T
        -entries_ vector~T~
        -index_ unordered_map~string, uint32_t~
    }
    class IAssetResolver {
        <<interface>>
        +resolve(string_view) path*
        +check(string_view) optional~string~*
        +resolveChecked(string_view, string_view) path
    }
    class FileSystemAssetResolver {
        -root_ path
    }
    class ValidationContext {
        +error(string)
        +require~T~(string, string_view) AssetHandle~T~
        +unknownReference(type, id, field)
    }
    class AssetLookup {
        <<interface>>
    }
    class IMetadataSource {
        <<interface>>
        +load(path) Result~json, AssetError~*
    }
    class JsonMetadataSource
    class AssetHandle~T~ {
        +uint32_t index
    }

    IAssetRepository <|-- ComponentAssetRepository~T~
    IAssetResolver <|.. FileSystemAssetResolver
    IMetadataSource <|.. JsonMetadataSource
    AssetDatabase "1" *-- "0..*" IAssetRepository : unique_ptr per metadata type
    AssetDatabase "1" *-- "1" IAssetResolver : unique_ptr
    AssetDatabase ..> IMetadataSource : loadFile(path, source)
    AssetDatabase ..> ValidationContext : one per entry in finalize
    ValidationContext --> AssetLookup : const pointer
    ComponentAssetRepository~T~ ..> AssetHandle~T~ : hands out
```

## 4. Ownership and lifetime

- `Application` owns the database (`assets_`), declared before every consumer. It is built by `loadAssets` and moved
  into place; parsers and validators that need state (the game's step and effect registries) capture `shared_ptr`s,
  not `this`, so the move is safe.
- The resolver is owned by the database (`unique_ptr`), so its address is stable; `ResourceCache` and the parsers of
  kinds with an image keep a reference to it.
- The raw JSON is kept only until `finalize`; then it is released and only repositories remain.

## 5. Runtime flow

```mermaid
flowchart TD
    A["AssetDatabase(config): resolver for config.assetRoot, engine kinds Sheet, AnimationSet"] --> B["game: registerFiles#lt;T#gt;(name, folder, suffix, read, validate), registerSection#lt;T#gt;(name, parser, validator)"]
    B --> C["loadFolder(root, source): one entry per asset file; loadFile(path, source): the entries of each registered section (first id wins, duplicates WARN)"]
    C --> D["finalize: kinds and sections in name order"]
    D --> E["parse every entry (a throwing parser is an error of that entry)"]
    E --> F["validate and link every parsed entry (ValidationContext, AssetLookup)"]
    F --> G{"errors?"}
    G -- "yes" --> H["throw AssetLoadException: every problem, one per line"]
    G -- "no" --> I["build one ComponentAssetRepository#lt;T#gt; each, release the JSON"]
    I --> J["find / handle / get for the rest of the run"]
```

- **One file per asset.** A kind registered with `registerFiles` is loaded by `loadFolder(root, source)`: each
  `<folder>/<id><suffix>` under the root is one entry, read through a `JsonReader` and then validated. Its errors are
  `<file>: <path>: <message>`. The engine's kinds are `Sheet` and `AnimationSet`. All content of the RPG is loaded this way.
- **Sections.** A file given to `loadFile` looks like `{"components": {"<Section>": {"<id>": {...}}}}`. Its errors are
  `<file>:<id>: <Section>: <message>`, in the same exception. Flappy's tuning file is one. Entries of a `registerFiles` kind
  in such a file are an error.
- **Images.** The readers pass `image` through `IAssetResolver::check`, so an image that leaves the asset root or doesn't
  exist is a content error of its file.
- **Linking.** `ValidationContext::require<T>(id, field)` checks that `id` names an entry of `T` and returns the handle it
  will have.
- **Lookups.** `find<T>` for an unregistered type asserts (programmer error); an unknown id returns `nullptr` or an
  invalid handle.

## 6. Notes and risks

- An empty asset root (unit tests) disables `check`: nothing is verified against the file system.
- Duplicate ids in sections keep the first entry with a WARNING; they are not an error.
- There is no runtime reload: the immutability after `finalize` is what makes held pointers safe.

## 7. Source references

| Topic | File |
|---|---|
| Lifecycle and file format | `engine/include/engine/assets/AssetDatabase.h` |
| Engine kinds, `loadFolder`, `loadFile`, `finalize` | `engine/src/assets/AssetDatabase.cpp` |
| Link checks | `engine/include/engine/assets/ValidationContext.h` |
| Files by folder and suffix | `engine/include/engine/assets/AssetFiles.h` |
| Strict reads | `engine/include/engine/assets/JsonReader.h` |
| Root and existence check | `engine/src/assets/FileSystemAssetResolver.cpp` |
| Repository layout | `engine/include/engine/assets/repositories/ComponentAssetRepository.h` |
