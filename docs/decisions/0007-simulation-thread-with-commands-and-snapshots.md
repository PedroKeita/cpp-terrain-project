# ADR-0007: The simulation runs on its own thread; the UI sends commands and reads snapshots

**Date**: 2026-12-06
**Status**: accepted
**Deciders**: PedroKeita asked for a live sandbox; the AI assistant proposed this design and PedroKeita approved it

## Context
A simulation step (about 18 ms, ADR-0006) on the UI thread would make drawing and camera movement stutter. The UI also needs to change the world (pour material, sculpt, set the wind) while it is running.

## Decision
`MaterialSimulation` owns the `MaterialWorld` on a `std::thread` ticking at 30 Hz. The UI never touches the world: it enqueues commands (`std::function<void(MaterialWorld&)>`) under a mutex, and reads the latest immutable `Snapshot` through a `shared_ptr`. Commands still apply while paused. Each command and step runs guarded: an exception is counted and published in the snapshot instead of terminating the process.

## Alternatives considered
### Step on the UI thread with a timer
- **Pros**: no concurrency at all.
- **Cons**: every step blocks input and rendering.
- **Why not**: the app has to stay responsive.
### Shared world with fine-grained locks
- **Pros**: no copying of layers.
- **Cons**: locks across the whole step, and data races are easy to introduce.
- **Why not**: snapshots make ownership simple: one writer thread, readers get copies.

## Consequences
### Positive
- Smooth UI; only one thread ever writes the world, so the step code needs no locks.
- Failures reach the status bar instead of closing the app.
### Negative
- Each published frame copies the layers (memory and bandwidth per frame).
### Risks
- A step that throws would throw every tick; the simulation pauses itself after one.
