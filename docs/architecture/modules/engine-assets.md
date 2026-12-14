# engine-assets

Folders: `engine/include/engine/assets` (with `metadata/`, `repositories/`, `source/`), `engine/src/assets`.

## 1. Overview

`AssetDatabase` holds all content metadata (JSON), one read-only repository per metadata type. It is filled once at
startup: sections are registered, files are loaded, and `finalize()` parses, validates and links everything, failing
with one exception that lists every content error. Afterwards it is immutable, so `const T*` and `AssetHandle<T>`
values stay valid for its whole life. Asset references in content (`assets://...`) are resolved by an
`IAssetResolver` under one asset root.

## 2. Important types

| Type | Role |
|---|---|
| `AssetDatabase` | `registerSection<T>`, `registerFiles<T>`, `registerArchetypeField`, `loadFile`, `loadFolder`, `finalize`, then `find<T>`, `handle<T>`, `get<T>`, `repository<T>`, `resolver()`. |
| `ComponentAssetRepository<T>` | Entries in id order in a vector plus an id → index map; built by `finalize` from parsed entries. |
| `IAssetRepository` | Empty type-erased base; the database maps `typeid(T)` to a repository and casts back in `repository<T>()`. |
| `AssetHandle<T>` | A typed index into the repository of `T`; invalid when the id was unknown. |
| `ValidationContext` | Given to validators: `error`, `errorAt(path, message)`, `require<T>(id, field)` (the link check, returns a handle), `unknownReference`, `anyIdStartsWith<T>`. Messages come out as `file:id: Section: message`, or `file: path: message` for an entry that is its own file. |
| `AssetLookup` | What validators see of the other sections during `finalize`: the ids and the index each will get. |
| `IMetadataSource`, `JsonMetadataSource` | Load a file into JSON as a `Result<json, AssetError>` (never throws). |
| `IAssetResolver`, `FileSystemAssetResolver` | `resolve(reference)` → path under the root; `check(reference)` rejects a reference that leaves the root or names no file; `resolveChecked` throws that for parsers. |
| `JsonReader` | Strict access to one JSON object: `required<T>`, `optional`, `object`, `child`, `forEachObject`, `contains`, `vec2`, `range`, `rect`, `oneOf`, then `finish()`, which reports keys nobody read. Collects every problem as `<path>: <message>`. Used by `registerFiles` kinds, `ComponentRegistry` and `PrefabLibrary` ([engine-ecs](engine-ecs.md)); the old sections still parse with `at`/`value`. |
| `Sheet` | `sheets/<id>.sheet.json`: one image, its pixels per tile and scale, and named frames. |
| `AnimationSet` | `animations/<id>.anim.json`: named clips with their scale. Both layouts (`rows8`, `strips`) and copies become the same `Clip`: `frameCount`, `duration(frame)`, `frameRect(direction, frame)`. |
| `Rows8` | The direction order of the `rows8` layout: `rowFor(direction)`, clockwise from down. |
| `findAssetFiles(folder, suffix)` | The files of one kind with the id each path gives (`props/tree_medium`), in id order. Skips names starting with `_`. |
| Engine metadata | `RenderAssetMetadata` (`RenderData`: texture path, rect, scale), `CollisionAssetMetadata` (`CollisionData`), `AnimationAssetMetadata`, `ArchetypeDefinition` (`render`, `collision`, `animation` ids plus every other field as a string). |
| `AssetError`, `AssetLoadException` | A recoverable lookup failure (`Result`), and the fatal startup failure. |

## 3. Class relationships

```mermaid
classDiagram
    class AssetDatabase {
        +registerSection~T~(name, parser, validator, defaults)
        +registerArchetypeField(string, ArchetypeFieldLink)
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

- `Application` owns the database (`assets_`), declared before every consumer. It is built by `LoadAssets` and moved
  into place; parsers and validators that need state (the game's step and effect registries) capture `shared_ptr`s,
  not `this`, so the move is safe.
- The resolver is owned by the database (`unique_ptr`), so its address is stable; `ResourceCache` and the game's
  `PmdAnimation` parser keep a reference to it.
- Raw section JSON is kept only until `finalize`; then it is released and only repositories remain.

## 5. Runtime flow

```mermaid
flowchart TD
    A["AssetDatabase(config): resolver for config.assetRoot, engine sections Render, Collision, Animation, archetypes"] --> B["game: registerSection#lt;T#gt;(name, parser, validator), registerArchetypeField(field, link)"]
    B --> C["loadFolder(root, source): one entry per asset file; loadFile(path, source) per metadata file: each registered section accumulates its entries (first id wins, duplicates WARN)"]
    C --> D["finalize: sections in name order"]
    D --> E["parse every entry (a throwing parser is an error of that entry)"]
    E --> F["validate and link every parsed entry (ValidationContext, AssetLookup)"]
    F --> G{"errors?"}
    G -- "yes" --> H["throw AssetLoadException: every problem, one per line"]
    G -- "no" --> I["build ComponentAssetRepository#lt;T#gt; per section, release the JSON"]
    I --> J["find / handle / get for the rest of the run"]
```

- **Sections.** A file looks like `{"defaults": {...}, "components": {"<Section>": {"<id>": {...}}}, "archetypes": {...}}`.
  A section is either under `components` or at the root (`archetypes`). With `FileDefaults::Apply` the file's
  `defaults` object is merged into each entry first (entry keys win).
- **One file per asset.** A kind registered with `registerFiles` is loaded by `loadFolder(root, source)`: each
  `<folder>/<id><suffix>` under the root is one entry, read through a `JsonReader` and then validated like a section's. Its errors are
  `<file>: <path>: <message>`, in the same exception as the others. The engine's kinds are `Sheet` and `AnimationSet`;
  no shipped content uses them yet. Entries of such a kind inside a metadata file are an error.
- **Parsing.** The `Render` and `Animation` parsers resolve their `texture` through `resolveChecked`, so a texture
  that leaves the asset root or doesn't exist is a content error of that entry.
- **Linking.** `ValidationContext::require<T>(id, field)` checks that `id` exists in the section of `T` and returns
  the handle it will have. Archetypes check their engine fields (`render`, `collision`, the `animation` set prefix)
  and every other field through the link registered for it with `registerArchetypeField`; a field nobody registered
  fails the load.
- **Lookups.** `find<T>` for an unregistered type asserts (programmer error); an unknown id returns `nullptr` or an
  invalid handle.

## 6. Notes and risks

- An empty asset root (unit tests) disables `check`: nothing is verified against the file system.
- Duplicate ids across files keep the first entry with a WARNING; they are not an error.
- There is no runtime reload: the immutability after `finalize` is what makes held pointers safe.

## 7. Source references

| Topic | File |
|---|---|
| Lifecycle and file format | `engine/include/engine/assets/AssetDatabase.h` |
| Engine sections, `loadFile`, `finalize` | `engine/src/assets/AssetDatabase.cpp` |
| Link checks | `engine/include/engine/assets/ValidationContext.h` |
| Files by folder and suffix | `engine/include/engine/assets/AssetFiles.h` |
| Strict reads | `engine/include/engine/assets/JsonReader.h` |
| Root and existence check | `engine/src/assets/FileSystemAssetResolver.cpp` |
| Repository layout | `engine/include/engine/assets/repositories/ComponentAssetRepository.h` |
