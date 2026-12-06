---
tags: [terrain, tooling, ci]
updated: 2026-12-05
---

# Ferramentas e Qualidade

Voltar: [[00 - Index]] · Ver: [[Plano de Refatoração]], [[Problemas Conhecidos]]

## Comandos do dia a dia
```bash
# Núcleo + testes (não precisa de Qt)
cmake -S . -B build -DTERRAIN_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure

# App completo
cmake -S . -B build && cmake --build build
```

## CI
Hoje só existe `docs.yml` (Doxygen → gh-pages). **Falta build + testes.**

Proposta `.github/workflows/ci.yml`:
| Job | O quê |
|---|---|
| `core-tests` (ubuntu, windows) | `-DTERRAIN_BUILD_APP=OFF`, build, `ctest` |
| `sanitizers` (ubuntu, clang) | `-fsanitize=address,undefined`, `ctest` |
| `app-build` (ubuntu) | Qt via `jurplel/install-qt-action`, compila o app (sem rodar) |
| `format` | `clang-format --dry-run --Werror` |
| `shaders` | `glslangValidator` nos `.glsl` (após [[Plano de Refatoração#R9 — Shaders em arquivos]]) |

## Formatação e lint
- **clang-format**: criar `.clang-format` (sugestão: base `Google`, `IndentWidth: 4`, `ColumnLimit: 110`) para casar com o estilo atual.
- **clang-tidy**: `bugprone-*, performance-*, modernize-*, readability-identifier-naming` com o `compile_commands.json` (`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`).
- **cppcheck** opcional.

## Cobertura
```bash
cmake -S . -B build-cov -DTERRAIN_BUILD_APP=OFF -DCMAKE_CXX_FLAGS="--coverage"
cmake --build build-cov && ctest --test-dir build-cov
gcovr -r . --filter "src/(generation|sandbox|life|output)"   # meta: ≥ 80% no núcleo
```

## Testes que faltam
- **GUI (Qt Test):** `PaintWidget::layers()` (pintar programaticamente e checar máscara), coalescência de `MainWindow::onGenerateTerrain`.
- **Golden tests:** gerar um esboço fixo com seed fixa e comparar com heightmap salvo (tolerância) → detecta regressão visual.
- **Benchmark** (Google Benchmark): solver, erosão, pipeline em 256²/512².

## Profiling
- **Tracy** (frame/zone profiler, ótimo para a thread de geração) ou `perf`/VTune.
- **RenderDoc** para depurar a viewport OpenGL (shaders, buffers).

## Dependências
- Hoje: Eigen/GoogleTest via `FetchContent` (git, porque o curl do CMake nesta máquina falha no TLS).
- Opcional: **vcpkg manifest** (`vcpkg.json`) + **CMakePresets.json** (`dev`, `release`, `asan`) para padronizar.

## Obsidian
- Abrir `docs/wiki` como vault, ou criar um link simbólico dentro do seu vault.
- Adicionar ao `.gitignore`: `docs/wiki/.obsidian/workspace*.json` (estado de janela muda toda hora).
- Plugins úteis: **Dataview** (consultar tabelas por tag), **Mermaid** já é nativo.
