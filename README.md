# cpp-terrain-project

[![CI](https://github.com/PedroKeita/cpp-terrain-project/actions/workflows/ci.yml/badge.svg)](https://github.com/PedroKeita/cpp-terrain-project/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C)

Leia em português: [README_BR.md](README_BR.md)

## 1. What it is

A desktop tool for prototyping game and tabletop RPG terrain in seconds. You sketch a map in 2D with brushes that
mean something (ridge, valley or river, plateau, water) and it becomes a 3D terrain you can orbit, walk on and export
to Unity, Unreal or Blender. On top of the terrain there is a physical sandbox: pour sand, water, lava or ice, set a
fire, turn on the wind, and see how the map behaves before you use it.

The problem: blocking out a believable landscape in an engine or a modelling tool takes hours of sculpting. Here a
rough sketch gives mountains with erosion, rivers and lakes right away, and the same sketch with another seed gives
a variation.

It started as a university assignment (computer graphics) in 2025 and I kept developing it.

## 2. Demo

[![A sketch turning into 3D terrain, lava meeting water and a first-person walk](images/demo.gif)](images/terrain-sketch.mp4)

[Watch the full video](images/terrain-sketch.mp4) (40 seconds, with sound).

![2D sketch](images/before-convert.png)
![3D terrain](images/after-convert.png)

Download the Windows build (no install needed) from the
[latest release](https://github.com/PedroKeita/cpp-terrain-project/releases/latest).

## 3. Stack and why

| Technology | Why |
|---|---|
| **C++17** | The heavy parts are numeric loops over large grids (solver, erosion, a 30 Hz simulation); they need native speed and control over memory. |
| **Eigen** | Sparse linear algebra for the Poisson solver and dense arrays for every grid. Header-only, so the core builds with nothing else ([ADR-0001](docs/decisions/0001-core-library-with-eigen-only.md)). |
| **Qt 5.15 / 6 Widgets** | Cross-platform desktop UI with a painting canvas and an embedded OpenGL widget. |
| **OpenGL 3.3 + GLSL** | Live 3D view in the same window, with my own shaders for terrain, water, lava and fire ([ADR-0004](docs/decisions/0004-own-opengl-viewport.md)). |
| **CMake + presets** | One build description for Linux, Windows and CI; `cmake --workflow --preset core` builds and tests in one command. |
| **GoogleTest** | Unit and integration tests of the core, without a GUI. |
| **clang-format / clang-tidy** | Formatting and bug-finding static analysis, pinned versions so every machine agrees. |
| **Docker, GitHub Actions** | Same build anywhere; CI runs lint, tests on GCC and MSVC, sanitizers, a coverage gate and publishes releases. |

## 4. Architecture

```mermaid
flowchart LR
    subgraph app["Desktop app: Qt + OpenGL"]
        paint["Sketch canvas"] --> window["MainWindow"]
        window --> view["3D view"]
    end
    subgraph core["terrain_core: Eigen only, no Qt"]
        gen["generation: Poisson, noise, erosion"]
        sim["simulation thread: materials, heat, wind"]
        out["export: PNG / RAW / PGM / OBJ"]
    end
    window -- "worker thread" --> gen -- "heightmap" --> window
    window -- "commands" --> sim -- "snapshots" --> window
    window --> out
```

Two layers: every algorithm lives in `terrain_core`, a library that does not know about Qt and is fully unit tested;
the app only draws, forwards input and shows results. The sandbox runs on its own thread: the UI sends commands and
reads immutable snapshots, so only one thread ever writes the world. Details, data flow and threads:
[docs/architecture.md](docs/architecture.md).

## 5. Run locally

Prerequisites: CMake 3.25+, Ninja, a C++17 compiler (GCC, Clang, MSVC or MinGW) and Qt 5.15+ or 6 for the app.
Eigen and GoogleTest are downloaded by CMake. There is no configuration or secret to set, so there is no `.env` file.

```bash
git clone https://github.com/PedroKeita/cpp-terrain-project.git
cd cpp-terrain-project
make run              # builds the app with the "app" preset and starts it
```

Without `make`: `cmake --preset app && cmake --build --preset app`, then run `out/app/cpp-terrain-project`.
On Windows, `make` is `mingw32-make` from Qt's MinGW, run from Git Bash.

**Controls**

| Where | Input | Action |
|---|---|---|
| Sketch | `1`-`8`, left drag | Pick a brush (ridge, valley, plateau, water, eraser, flowers, sheep, deer) and paint |
| Sketch | `[` `]`, `G`, `N`, `Ctrl+Z` | Brush size, generate, new seed, undo |
| 3D view | Left / right drag, wheel, double-click | Orbit, pan, zoom, reset |
| 3D view | `T` | Sculpt mode: raise, lower, smooth, flatten, or pour materials from the palette |
| 3D view | `P` | Play / pause the material simulation |
| 3D view | `F`, then `WASD`, `Space`, `Shift`, `Esc` | Walk on the terrain in first person |
| Toolbar | Export | 16-bit PNG (Unreal), RAW (Unity), PGM, or an OBJ mesh |

## 6. Run the tests

```bash
make test             # core library + 154 tests, no Qt needed
make lint             # clang-format check + clang-tidy (pip install -r requirements-dev.txt)
make docker-test      # the same in Docker, nothing to install but Docker
make docker-coverage  # line coverage report in out/coverage-report, fails below 80%
```

Tests are unit tests per module (`tests/<domain>/`) and integration tests (`tests/integration/`) that go from a
sketch to a file on disk and read it back, and pour water on a generated terrain to check it reaches the drawn
lake. Line coverage of the core is 97-98%.

## 7. Technical decisions and trade-offs

Each one has a short record with the context, the rejected alternatives and what it costs, in
[docs/decisions/](docs/decisions/README.md). The main ones:

- A GUI-free core with Eigen only: tests run anywhere, at the cost of writing small image filters myself.
- Screened Poisson interpolation for strokes: always solvable and natural slopes, but peaks need a sharpening pass.
- Droplet erosion on the CPU, capped at a 512 grid: deterministic and testable, fine detail limited on huge maps.
- A cascadic solver above 320x320: 1.9 s instead of 7.5 s at 1025x1025, with a small approximation error.
- Sandbox on heightfield layers, not voxels: about 18 ms per step for the whole map, but no caves or overhangs.

## 8. How I used AI

I used an AI coding assistant (Claude Code) on this project after the university version, and I want to be clear
about who did what.

**What I wrote:** the terrain generation calculations and algorithms (the constraint system, noise, the overall
pipeline) are mine. The AI proposed two optimisations there, droplet erosion and the cascadic solver, and I accepted
them after the measurements in [ADR-0003](docs/decisions/0003-droplet-erosion-on-a-capped-grid.md) and
[ADR-0005](docs/decisions/0005-cascadic-solver-for-large-maps.md).

**What I delegated:** the material sandbox (sand, water, lava, fire, wind, reactions and its thread) was written by
the AI from my requests: I asked for something in the spirit of falling-sand games but on the 3D terrain, and approved
the design. I also delegated the refactor that moved logic out of the window into the tested core, the test suite,
the build and CI setup (presets, Docker, Makefile, GitHub Actions, releases) and most of the documentation.

**How I reviewed it:** the AI worked in small steps and stopped for my approval at the end of each one. I read the
diffs, ran the app to see if the behaviour made sense, and required tests first and a green CI.

**Where the AI got it wrong and how it was fixed:**

- **Lava that did not move.** The damping of the fluid flow was applied per substep instead of per second, so the
  lava stopped almost immediately. I saw it in the app; it was changed to damping per second, which behaves the same
  at any step size.
- **Water left a film over the whole map.** The fluid model never let a thin layer go to zero. Fixed by letting very
  thin water soak into the ground, and the test was changed to check that water runs downhill.
- **Green checks that checked nothing.** clang-tidy reported zero warnings because it could not find the MinGW
  headers and failed silently; later the formatting check passed because it was given an empty file list. Both were
  caught by breaking the code on purpose and seeing that the check still passed. Now the check refuses an empty list.
- **A crash with no message.** An exception thrown inside the simulation thread would terminate the whole app. Found
  while reviewing error handling; every command now runs guarded, failures are counted and shown in the status bar.

What I take from it: AI output, including its own verification, needs verification. A test that never failed proves
nothing, so for the important checks I make sure they fail when the code is broken.

## 9. Known limitations and next steps

**Limitations**

- Fire spreads too fast: most of a forest burns in about 12 seconds.
- Materials are not part of undo, and are not exported with the terrain.
- Regenerating the sketch drops rock formed by cooled lava.
- The heightfield model cannot represent caves or overhangs.
- The 3D mesh is rebuilt every simulation frame; fine at 384x384, wasteful above.
- The release is Windows only; Linux and macOS users build from source.

**Next steps**

- More of the sandbox: rain, erosion and mud; snow and avalanches; wind-blown dunes; oil and salt water; a climate.
- Save and load a whole scene (sketch, sculpting and materials).
- Update only the changed parts of the mesh each frame.
- A Linux AppImage in the release workflow.

## License

[MIT](LICENSE)
