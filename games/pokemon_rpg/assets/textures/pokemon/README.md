# Pokemon sprites

The game reads its Pokemon sprites from this folder. They are copyrighted, so they are not in this repository: only this
file is.

The game needs one folder for each Pokemon, named by its id:

```
textures/pokemon/
  bulbasaur/
    AnimData.xml
    Idle-Anim.png
    Idle-Shadow.png
    Walk-Anim.png
    Walk-Shadow.png
    ...
```

- **Which Pokemon:** each file `<id>.prefab.json` in [`prefabs/forms/`](../../prefabs/forms/) needs the folder `<id>`.
- **Where they come from:** the [PMD sprite collection](https://sprites.pmdcollab.org/). A folder is used as it is
  downloaded, with all its files.
- **Check them** with `python games/pokemon_rpg/scripts/import_pokemon.py --check`, from the root of the repository.

Credits and the disclaimer: [CREDITS.md](../../credits/CREDITS.md).
