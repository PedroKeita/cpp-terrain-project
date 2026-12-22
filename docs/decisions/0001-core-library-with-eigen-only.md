# ADR-0001: A GUI-free core library that depends only on Eigen

**Date**: 2026-12-05 (the university version, from 2025-12, used OpenCV and libigl)
**Status**: accepted
**Deciders**: PedroKeita

## Context
The first version kept all the terrain logic inside the Qt `MainWindow` and depended on OpenCV and libigl. Building OpenCV on Windows was the hardest step for anyone trying to run the project, and OpenCV was only used for a Sobel filter and a grayscale conversion. With the logic inside the window, none of it could be tested without opening the GUI.

## Decision
All terrain, sandbox and export code lives in `terrain_core`, a static library that depends only on Eigen (header-only, fetched by CMake). Qt and OpenGL are used only by the app in `src/app` and `src/view`.

## Alternatives considered
### Keep OpenCV
- **Pros**: mature image filters ready to use.
- **Cons**: a large binary dependency that is painful to build on Windows, for two small functions.
- **Why not**: the cost was far bigger than what it gave; Sobel is a few lines over an Eigen matrix.

### Keep the logic in the Qt classes
- **Pros**: no refactor.
- **Cons**: tests need a GUI; logic and widgets change together.
- **Why not**: testing without a screen was one of the goals.

## Consequences
### Positive
- The 154 tests build and run without Qt, on Linux, Windows and in Docker.
- A fresh clone builds with only CMake, a compiler and (for the app) Qt.
- The core could back a CLI or a WebAssembly build later without changes.
### Negative
- Image operations the project needs are written by hand.
### Risks
- New code may drift back into the GUI. Mitigation: logic found in the window is moved to the core with tests (the wind mapping and the export format were moved this way).
