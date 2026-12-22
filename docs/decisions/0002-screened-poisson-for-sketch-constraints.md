# ADR-0002: Screened Poisson interpolation turns strokes into terrain

**Date**: 2026-12-05
**Status**: accepted
**Deciders**: PedroKeita (from research and the university course)

## Context
Each brush stroke (ridge, valley, plateau, water) fixes the height of the cells it covers; everything between strokes must be filled with slopes that look natural. The earlier approach, distance to the stroke plus a falloff curve, produced vertical "walls" around strokes instead of mountainsides.

## Decision
Solve a screened Poisson system: strokes are weighted height constraints, a Laplacian term keeps the surface smooth, and a small screening term (epsilon) pulls free cells towards the base level. The sparse system is solved with Eigen (LDLT, or a cascadic solver on large maps, see ADR-0005). A power curve afterwards sharpens peaks.

## Alternatives considered
### Distance transform + falloff (previous version)
- **Pros**: simple and fast.
- **Cons**: shapes depend on distance only, so strokes become walls; strokes do not blend into each other.
- **Why not**: the visual result was the main problem with the project.
### Plain Laplace interpolation
- **Pros**: smooth result.
- **Cons**: the system is singular where there are no constraints (an empty sketch).
- **Why not**: the screening term keeps the matrix symmetric positive definite in every case.
### Biharmonic interpolation
- **Pros**: even smoother, rounder hills.
- **Cons**: a 13-point stencil, denser matrix, slower solve.
- **Why not**: the gain did not justify the cost for a live preview.

## Consequences
### Positive
- Always solvable, and epsilon controls how wide mountains spread.
- Overlapping strokes blend instead of stacking.
### Negative
- Poisson surfaces are convex near peaks, so a separate sharpening step is needed.
### Risks
- Solve time grows with the map size; handled in ADR-0005.
