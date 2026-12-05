---
tags: [terrain, adr, decisoes]
updated: 2026-12-05
---

# Decisões

Voltar: [[00 - Index]] · Formato curto estilo ADR: contexto → decisão → consequência.

### D1 — Núcleo só com Eigen (2026-12-05)
**Contexto:** a lógica estava em `MainWindow` e dependia de Qt/OpenCV; sem testes.
**Decisão:** `terrain_core` independente de GUI; Eigen e GoogleTest via FetchContent.
**Consequência:** testes rodam sem Qt; viabiliza CLI/headless no futuro.

### D2 — Remover OpenCV (Fase 1)
O único uso era Sobel/escala de cinza. Sobel próprio em Eigen (depois também removido). Build muito mais simples.

### D3 — Screened Poisson com restrições ponderadas (Fase 1)
**Alternativas:** distância + falloff (antigo, gerava "paredes"), Laplace puro (singular sem restrições), biharmônico (mais suave, mas 13 pontos e mais lento).
**Decisão:** screened Poisson + LDLT: sempre SPD, controla a largura das montanhas por `ε`.
**Consequência:** precisa de `sharpenPeaks` para perfis côncavos.

### D4 — Erosão por gotas na CPU (Fase 2)
**Alternativas:** água rasa/pipe model (melhor, mas pede GPU), stream power (escala grande).
**Decisão:** gotas (Beyer) — simples, determinístico, ~0,5 s em 256².
**Consequência:** densidade em gotas/célula; rios/água re-impostos depois.

### D5 — Viewport própria com QOpenGLWidget (Fase 3)
**Contexto:** libigl abria janela GLFW separada e bloqueava a UI.
**Decisão:** `QOpenGLWidget` + GLSL 330 core; remover libigl/GLFW/glad.
**Consequência:** exige OpenGL 3.3; ganho grande de UX (prévia ao vivo).

### D6 — Prévia ao vivo na resolução cheia
Pipeline tem constantes em células (ver [[Plano de Refatoração#R1 — Independência de resolução]]); gerar em resolução menor mudaria o visual. Como o pipeline leva ~1 s, a prévia usa 256² com debounce de 300 ms.

### D7 — Commits
Conventional Commits em inglês, sem trailer de coautoria/assinatura.

### D8 — Erosão em grade limitada
*2026-12-05*
**Contexto:** custo da erosão cresce ~tamanho⁴ (gotas × vida × pincel); 1025² levava ~52 s.
**Decisão:** acima de 512², erodir numa grade reamostrada e somar a diferença ampliada.
**Consequência:** ravinas com o mesmo padrão em qualquer resolução; detalhe fino de erosão limitado a ~512².

### D9 — Solver cascádico para mapas grandes
*2026-12-05*
**Medições em 1025²:** LDLT 7,5 s · CG + Incomplete Cholesky 23,9 s · CG + Jacobi 11,2 s · **cascádico 1,9 s** (erro máx. ~0,45 em 100).
**Decisão:** `SolverMethod::Auto` usa LDLT até 320² e cascádico acima, com fallback para LDLT se o CG não convergir.
**Consequência:** prévia de 256² continua exata; exportação ~4× mais rápida no solver.

### D10 — Testes com runtime estático no MinGW
O `libstdc++-6.dll` do Git for Windows no PATH derrubava os testes (crash em `std::ofstream`).
`terrain_tests` linka com `-static` no MinGW; o app não (o deploy do Qt copia o runtime certo).
