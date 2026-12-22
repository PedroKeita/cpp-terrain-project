# ADR-0005: Cascadic conjugate gradient for large maps, LDLT for the preview

**Date**: 2026-12-05
**Status**: accepted
**Deciders**: PedroKeita, on a proposal from the AI assistant, chosen by measurement

## Context
The Poisson system of ADR-0002 has one unknown per cell. The preview (256x256) must be exact and fast; exports go up to 1025x1025, where a direct solve gets slow.

## Decision
`SolverMethod::Auto` uses a direct LDLT factorisation up to 320x320 and a cascadic conjugate gradient above it (solve on a coarse grid, upsample, refine on finer grids). If CG does not converge, it falls back to LDLT.

Measured at 1025x1025:

| Solver | Time |
|---|---|
| LDLT | 7.5 s |
| CG + incomplete Cholesky | 23.9 s |
| CG + Jacobi | 11.2 s |
| **Cascadic CG** | **1.9 s** (max error about 0.45 on a 100 height scale) |

## Alternatives considered
### LDLT everywhere
- **Pros**: exact and simple.
- **Cons**: 7.5 s at 1025.
- **Why not**: about 4x slower than cascadic for an error nobody can see.
### Preconditioned CG (incomplete Cholesky, Jacobi)
- **Pros**: standard iterative solvers in Eigen.
- **Cons**: slower than LDLT at this size in the measurement.
- **Why not**: the numbers above.

## Consequences
### Positive
- Exports about 4x faster in the solve step; the preview stays exact.
### Negative
- Two code paths to test, and large maps carry a small approximation error.
### Risks
- Non-convergence on unusual sketches; covered by the LDLT fallback.
