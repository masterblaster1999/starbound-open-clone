# Starbound Procedural C++ Clone (ASCII)

This project is a lightweight terminal-only prototype that demonstrates a
fully procedural data pipeline in C++:

- Galaxy generation from a seed
- Procedural star systems and planets
- Procedural terrain chunking (biome, tile type, mineable resources)
- Procedural creatures, combat, loot tables, surface caches, and simple quests
- Fuel/oxygen logistics and ambient procedural surface events
- Deterministic output when rerun with the same seed

## Expanded gameplay loop

- Fuel and oxygen systems for travel and surface movement.
- Orbit refueling command `f` and distance-based jump fuel cost.
- Surface cache nodes (`C`) lootable with command `l`.
- Crafting commands `c1`, `c2`, `c3` with recipe requirements.
- Consumables (`Medkit`, `O2 Cell`) via command `u`.

## Build

```powershell
cmake -S . -B build
cmake --build build
```

## Run

```powershell
.\build\starbound_clone.exe
```

Provide a seed at launch to reproduce the exact same galaxy, or leave blank for
a random seed.

You start with a small credit budget to buy fuel and experiment with crafting.
