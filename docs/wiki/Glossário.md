---
tags: [terrain, glossario]
updated: 2026-12-05
---

# Glossário

Voltar: [[00 - Index]]

- **Heightmap** — matriz de alturas `z(y, x)`; aqui `Eigen::MatrixXd` 256².
- **Camada / SketchLayers** — máscara [0,1] de um tipo de pincel (cume, vale, planalto, água).
- **Restrição** — alvo de altura + peso num pixel, usado pelo solver.
- **Screened Poisson** — Poisson com termo `ε(z − base)²`; mantém o sistema SPD e faz as formas decaírem.
- **SPD** — simétrica positiva-definida; permite Cholesky (`SimplicialLDLT`).
- **fBm** — *fractional Brownian motion*: soma de oitavas de ruído.
- **Ridged multifractal** — ruído "dobrado" `(1 − |n|)²`, gera cristas.
- **Domain warp** — deslocar as coordenadas de amostragem por outro ruído.
- **Densidade de erosão** — gotas de chuva por célula.
- **Talus / ângulo de repouso** — inclinação máxima estável de material solto (erosão térmica).
- **Stream power law** — erosão fluvial ∝ (área drenada)^m × (declive)^n.
- **EDT** — *Euclidean Distance Transform*.
- **MOC** — *Map of Content*, nota-índice do Obsidian.
