# Architecture

Two layers: a GUI-free core library that holds every algorithm and is fully unit tested,
and a Qt desktop app that only draws, forwards input and shows results
([ADR-0001](decisions/0001-core-library-with-eigen-only.md)).

```mermaid
flowchart LR
    subgraph app["Desktop app (Qt + OpenGL) — src/app, src/view"]
        paint["PaintWidget<br/>sketch canvas"]
        window["MainWindow<br/>tools, palette, export"]
        view["TerrainView<br/>QOpenGLWidget + GLSL"]
    end

    subgraph core["terrain_core — Eigen only, no Qt (include/, src/)"]
        gen["generation/<br/>Poisson solver, noise,<br/>droplet erosion"]
        sandbox["sandbox/<br/>MaterialWorld, sculpting, wind"]
        sim["MaterialSimulation<br/>own thread, 30 Hz"]
        out["output/<br/>mesh, PNG/RAW/PGM/OBJ export"]
        life["life/<br/>decorations, first-person walk"]
    end

    paint -- "sketch layers" --> window
    window -- "worker thread" --> gen
    gen -- "heightmap" --> window
    window -- "heightmap" --> view
    window -- "commands: pour, sculpt, wind" --> sim
    sim -- "owns" --> sandbox
    sim -- "immutable snapshots" --> window
    window -- "layers" --> view
    window --> out
    view --> life
    out -- "files" --> disk[("game engine /<br/>Blender")]
```

## Data flow

1. **Sketch -> terrain.** `PaintWidget` turns brush strokes into four masks (ridge, valley, plateau, water).
   `MainWindow` runs `generateLayeredTerrain` on a worker thread: the strokes become weighted constraints of a
   screened Poisson system ([ADR-0002](decisions/0002-screened-poisson-for-sketch-constraints.md),
   [ADR-0005](decisions/0005-cascadic-solver-for-large-maps.md)), then noise and droplet erosion add detail
   ([ADR-0003](decisions/0003-droplet-erosion-on-a-capped-grid.md)).
2. **Terrain -> screen.** The heightmap becomes a mesh drawn by `TerrainView`
   ([ADR-0004](decisions/0004-own-opengl-viewport.md)).
3. **Sandbox.** `MaterialSimulation` owns a `MaterialWorld` of heightfield layers on its own thread
   ([ADR-0006](decisions/0006-sandbox-on-heightfield-layers.md),
   [ADR-0007](decisions/0007-simulation-thread-with-commands-and-snapshots.md)). The UI enqueues commands and
   reads the latest snapshot every 33 ms.
4. **Export.** `output/` writes 16-bit heightmaps (Unity, Unreal) or an OBJ mesh (Blender).

## Threads

| Thread | Owns | Talks to the UI through |
|---|---|---|
| UI (Qt) | widgets, OpenGL context | — |
| Generation worker | one generation at a time | a result struct read when it finishes |
| Simulation | the `MaterialWorld` | a mutex-guarded command queue in, `shared_ptr<const Snapshot>` out |

## Folders

| Path | What |
|---|---|
| `include/terrain-generator/<domain>/` | public headers of the core, by domain |
| `src/<domain>/` | core sources, same domains |
| `src/app/`, `src/view/` | Qt app (not part of the library) |
| `tests/<domain>/`, `tests/integration/` | GoogleTest unit and integration tests |
| `docs/decisions/` | architecture decision records |
