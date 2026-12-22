# ADR-0004: Own 3D viewport with QOpenGLWidget instead of libigl

**Date**: 2026-12-05
**Status**: accepted
**Deciders**: PedroKeita

## Context
The terrain was shown with libigl's viewer, which opens its own GLFW window. The goal was to see the 3D terrain change while drawing, next to the sketch, in the same window.

## Decision
Render the terrain in a `QOpenGLWidget` embedded in the Qt window, with GLSL 330 core shaders (slope and height texturing, sun light, fog, water, material layers). libigl, GLFW and glad were removed.

## Alternatives considered
### Keep the libigl viewer
- **Pros**: no rendering code to write.
- **Cons**: a separate window; its event loop blocks the Qt UI, so no live preview.
- **Why not**: the live preview was the goal.
### Qt 3D / Qt Quick 3D
- **Pros**: higher-level scene graph.
- **Cons**: Qt 3D is deprecated; Quick 3D needs QML and does not fit a widgets app.
- **Why not**: a heightmap mesh with custom shaders is simple enough in plain OpenGL.

## Consequences
### Positive
- Live preview as you draw; one window; three dependencies fewer.
- Full control of shaders, used later for lava glow, flames and water.
### Negative
- Requires OpenGL 3.3, and the rendering code is ours to maintain.
### Risks
- Old GPUs without OpenGL 3.3: the app shows an error dialog instead of crashing.
