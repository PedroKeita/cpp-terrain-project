---
tags: [terrain, arquitetura]
updated: 2026-12-05
---

# Arquitetura

Voltar: [[00 - Index]] · Ver também: [[Pipeline de Geração]], [[Decisões]]

## Camadas

```mermaid
flowchart LR
    subgraph GUI["App Qt (cpp-terrain-project)"]
        MW[MainWindow] --> PW[PaintWidget]
        MW --> TV[TerrainView]
        TV --> SH[TerrainShaders.h]
    end
    subgraph CORE["terrain_core (só Eigen)"]
        LT[LayeredTerrain] --> CS[ConstraintSolver]
        LT --> NF[NoiseFields] --> PN[PerlinNoise]
        LT --> HE[HydraulicErosion]
        LT --> TF[TerrainFilters]
        TM[TerrainMesh]
        DT[DistanceTransform]
        TG[TerrainGenerator]
    end
    PW -- SketchLayers --> MW
    MW -- worker thread --> LT
    LT -- heightmap --> TV
    TV --> TM
```

**Regra principal:** o núcleo não conhece Qt. Tudo que é algoritmo fica em `terrain_core`
(testável sem GUI). A GUI só converte entrada/saída e orquestra threads.

## Módulos do núcleo

| Módulo | Arquivo | Responsabilidade | Em uso? |
|---|---|---|---|
| SketchLayers | `include/.../SketchLayers.h` | Máscaras por pincel (`ridge`, `valley`, `plateau`, `water`) | ✅ |
| ConstraintSolver | `src/generation/ConstraintSolver.cpp` | Screened Poisson com restrições ponderadas (LDLT) | ✅ |
| NoiseFields | `src/generation/NoiseFields.cpp` | fBm, ridged multifractal, domain warp, bilinear | ✅ |
| PerlinNoise | `src/generation/PerlinNoise.cpp` | Ruído de Perlin com semente | ✅ |
| HydraulicErosion | `src/generation/HydraulicErosion.cpp` | Erosão por gotas (Beyer 2015) | ✅ |
| TerrainFilters | `src/generation/TerrainFilters.cpp` | `applySoftErosion` (✅), `adaptiveSmooth` (⚠️ sem uso) | parcial |
| LayeredTerrain | `src/generation/LayeredTerrain.cpp` | Orquestra o pipeline inteiro | ✅ |
| TerrainMesh | `src/output/TerrainMesh.cpp` | Heightmap → vértices/normais/índices | ✅ |
| DistanceTransform | `src/generation/DistanceTransform.cpp` | EDT exata O(n) | ✅ fundo dos lagos (distância até a margem) |
| TerrainGenerator | `src/generation/TerrainGenerator.cpp` | Reconstrução de Poisson a partir de gradientes | ⚠️ sem uso |

> Os ⚠️ estão discutidos em [[Plano de Refatoração#R3 — Código sem uso]].

## GUI

| Classe | Papel |
|---|---|
| `MainWindow` | Layout (toolbar, splitter canvas│3D, barra inferior), geração em `QThread`, prévia ao vivo com debounce (300 ms) e coalescência de pedidos |
| `PaintWidget` | 4 máscaras `QImage` (uma por camada) + imagem composta para exibição; emite `sketchChanged` |
| `TerrainView` | `QOpenGLWidget` GL 3.3 core: terreno (textura por inclinação/altura, sol, névoa) + plano de água (fresnel, brilho do sol); câmera orbital |

## Threading
- A geração é uma função pura (`generateLayeredTerrain`) → roda em `QThread::create`.
- Progresso volta para a UI via `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`.
- Pedidos durante uma geração viram `regenerateQueued` (uma única re-execução).
- `~MainWindow` faz `worker->wait()` para não destruir membros com a thread viva.

## Build
- `CMakeLists.txt`: `terrain_core` (lib estática) · app (opção `TERRAIN_BUILD_APP`) · testes (`TERRAIN_BUILD_TESTS`).
- Eigen e GoogleTest via `FetchContent` (git) se não instalados.
- Qt5 ≥ 5.15 **ou** Qt6 (no Qt6 linka `OpenGL` + `OpenGLWidgets`).
