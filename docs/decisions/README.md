# Architecture Decision Records

Short records of the decisions that shaped this project: the context, what was chosen, what was rejected and what it costs. Format: [Michael Nygard's ADR](https://cognitect.com/blog/2011/11/15/documenting-architecture-decisions), template in [template.md](template.md).

| ADR | Title | Status | Date |
|-----|-------|--------|------|
| [0001](0001-core-library-with-eigen-only.md) | A GUI-free core library that depends only on Eigen | accepted | 2026-12-05 |
| [0002](0002-screened-poisson-for-sketch-constraints.md) | Screened Poisson interpolation turns strokes into terrain | accepted | 2026-12-05 |
| [0003](0003-droplet-erosion-on-a-capped-grid.md) | Droplet erosion on the CPU, on a capped grid for large maps | accepted | 2026-12-05 |
| [0004](0004-own-opengl-viewport.md) | Own 3D viewport with QOpenGLWidget instead of libigl | accepted | 2026-12-05 |
| [0005](0005-cascadic-solver-for-large-maps.md) | Cascadic CG for large maps, LDLT for the preview | accepted | 2026-12-05 |
| [0006](0006-sandbox-on-heightfield-layers.md) | The material sandbox simulates heightfield layers, not particles | accepted | 2026-12-06 |
| [0007](0007-simulation-thread-with-commands-and-snapshots.md) | Simulation thread with commands and snapshots | accepted | 2026-12-06 |

The architecture diagram is in [../architecture.md](../architecture.md).
