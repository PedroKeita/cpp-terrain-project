# ADR-0006: The material sandbox simulates heightfield layers, not particles

**Date**: 2026-12-06
**Status**: accepted
**Deciders**: PedroKeita asked for a falling-sand style sandbox on the 3D terrain; the AI assistant proposed this design and PedroKeita approved it

## Context
Users can pour sand, water, lava, ice and fire on the generated terrain and watch it react, to test a map before using it in a game. The terrain is a 2D heightmap of 384x384 cells shown in 3D, and the simulation has to run at an interactive rate on a laptop CPU.

## Decision
Every cell holds a stack of layer heights (rock, glass, ice, sand, ash, lava, water) plus fields with no height (vegetation, fire, steam, temperature). Powders slide to their angle of repose, fluids move with the virtual-pipe model, which conserves volume exactly, and heat diffuses between neighbours. Reactions (lava + water -> glass + steam, burning, melting) change layer heights.

## Alternatives considered
### Particle / voxel falling sand (cellular automaton in 3D)
- **Pros**: overhangs, caves, splashes.
- **Cons**: 384x384 by a few hundred voxels high is tens of millions of cells per step.
- **Why not**: far beyond a CPU step budget of a few milliseconds.
### GPU compute
- **Pros**: fast.
- **Cons**: logic in shaders cannot be unit tested and breaks the GUI-free core (ADR-0001).
- **Why not**: testability came first.

## Consequences
### Positive
- One step of the full map takes about 18 ms on the CPU, and every rule has unit tests.
- Mass is conserved by construction, which the tests check.
### Negative
- No overhangs or caves: a cell has one height per layer.
### Risks
- Each new material adds a layer to every cell; memory grows linearly with materials.
