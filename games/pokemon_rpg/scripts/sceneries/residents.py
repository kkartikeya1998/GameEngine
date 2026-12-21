"""Who lives in a biome, and how rare each Pokemon is (docs/20_wild_pokemon, D210, D211).

Each blueprint has a table WILD: species -> (rarity, lowest and highest level, its maps). make_sceneries.py paints nothing
unless the maps have exactly these Pokemon. The game itself doesn't know the rarities.
"""
RARITIES = {"common": (3, 3), "uncommon": (2, 2), "rare": (1, 1), "ultra rare": (1, 1)}  # species in a biome, maps of each
PER_MAP = (4, 9)
EVERYWHERE = ("route_1", "village", "route_2")


def problems(biome: str, table: dict, scenes: list) -> list:
    """What is wrong with a biome's table, and where its painted scenes differ from it."""
    found = []
    for rarity, (species, _) in RARITIES.items():
        named = [name for name, (its, _, _) in table.items() if its == rarity]
        if len(named) != species:
            found.append(f"{biome}: {len(named)} {rarity} Pokemon ({', '.join(named)}), not {species}")
    for name, (rarity, _, maps) in table.items():
        if rarity not in RARITIES:
            found.append(f"{biome}: {name} is '{rarity}'; there are {', '.join(RARITIES)}")
        elif len(set(maps)) != RARITIES[rarity][1]:
            found.append(f"{biome}: {name} is {rarity}, so it lives in {RARITIES[rarity][1]} of the maps, not in {', '.join(maps)}")

    for scene in scenes:
        here = scene.id.split("/")[-1]
        if not PER_MAP[0] <= len(scene.wilds) <= PER_MAP[1]:
            found.append(f"{scene.id}: {len(scene.wilds)} wild Pokemon, not {PER_MAP[0]} to {PER_MAP[1]}")
        placed = [species for species, _ in scene.wilds]
        for species, levels in scene.wilds:
            if species not in table:
                found.append(f"{scene.id}: {species} isn't in the table of the {biome}")
            elif not table[species][1][0] <= levels[0] <= levels[1] <= table[species][1][1]:
                found.append(f"{scene.id}: {species} has the levels {levels}, which aren't within {table[species][1]}")
        for species, (rarity, _, maps) in table.items():
            if here in maps and species not in placed:
                found.append(f"{scene.id}: {species} should live here and isn't placed")
            elif here not in maps and species in placed:
                found.append(f"{scene.id}: {species} is placed, but the table has it in {', '.join(maps)}")
            if rarity == "ultra rare" and placed.count(species) > 1:
                found.append(f"{scene.id}: {species} is ultra rare and is placed {placed.count(species)} times")
    unknown = {name for _, _, maps in table.values() for name in maps} - {scene.id.split("/")[-1] for scene in scenes}
    return found + [f"{biome}: the table names '{name}', which is no map" for name in sorted(unknown)]
