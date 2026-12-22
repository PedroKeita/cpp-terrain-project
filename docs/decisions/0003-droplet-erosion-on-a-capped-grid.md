# ADR-0003: Droplet hydraulic erosion on the CPU, on a capped grid for large maps

**Date**: 2026-12-05
**Status**: accepted
**Deciders**: PedroKeita, on a proposal from the AI assistant, checked against measurements

## Context
Solved terrain is too smooth to look real; gullies and sediment fans come from water erosion. The preview has to stay interactive, and the code must stay testable without a GPU (ADR-0001). Erosion cost grows roughly with the fourth power of the map size (more droplets, longer lives, wider brushes): a 1025x1025 export took about 52 s.

## Decision
Use droplet-based erosion (thousands of simulated raindrops that pick up and deposit sediment) on the CPU, with a fixed seed so results are deterministic. Above 512x512 the erosion runs on a resampled 512 grid and the height change is upsampled and added back.

## Alternatives considered
### Shallow-water / virtual-pipe erosion
- **Pros**: more physically complete (rivers, lakes).
- **Cons**: needs many iterations; practical only on the GPU.
- **Why not**: it would tie the core to a GPU and break headless tests.
### Stream-power erosion
- **Pros**: good at continental scale.
- **Cons**: the wrong scale for a hand-drawn map of a few kilometres.
- **Why not**: it does not produce the small gullies users see.

## Consequences
### Positive
- About 0.5 s at 256x256, deterministic for tests and for sharing a seed.
- Large exports finish in seconds, with the same gully pattern at any resolution.
### Negative
- Fine erosion detail is limited to what a 512 grid can hold.
- Drawn rivers and lakes must be re-imposed after erosion so sediment does not fill them.
### Risks
- The droplets-per-cell density is a tuning constant; changing it changes every saved seed's look.
