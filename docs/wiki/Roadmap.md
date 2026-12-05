---
tags: [terrain, roadmap]
updated: 2026-12-05
---

# Roadmap

Voltar: [[00 - Index]] · Ver: [[Ideias de Features]], [[Plano de Refatoração]]

## ✅ Concluído
| Fase | Conteúdo | Commits (develop) |
|---|---|---|
| 0 — Base | Pipeline extraído para `terrain_core`, EDT O(n), **fix do solver de Poisson** (correlação 0,01 → >0,95), GoogleTest, Qt5/Qt6 | `8ac86ab`…`8f13644` |
| 1 — Pincéis semânticos | Cume/Vale/Planalto/Água/Borracha, screened Poisson, ridged noise, warp, seed, remoção do OpenCV | `d59f9e0`…`4944fa3` |
| 2 — Erosão | Erosão hidráulica por gotas, slider "Erosion", geração em thread | `5ec83d0`…`a64494a` |
| 3 — Viewport | `QOpenGLWidget` + shaders, tela dividida, prévia ao vivo, remoção libigl/GLFW/glad | `6a5df17`…`523189e` |

## 🔜 Próximo: validação (bloqueante)
- [ ] Compilar o app (Qt) e rodar — Fases 1–3 nunca foram compiladas. Ver [[Problemas Conhecidos]].
- [ ] CI de build + testes ([[Ferramentas e Qualidade#CI]]).

## Fase 4 — Exportação e produtividade
- [ ] Exportar heightmap **PNG 16-bit** e **RAW 16-bit** (Unity/Unreal) + **OBJ**.
- [ ] Salvar/abrir projeto (camadas + parâmetros + seed) em JSON + PNGs.
- [ ] Desfazer/refazer no canvas (pilha de snapshots das máscaras).
- [ ] Resolução de exportação maior (512/1024) → depende de [[Plano de Refatoração#R1 — Independência de resolução]].

## Fase 5 — Documentação
- [ ] READMEs com novos prints/GIFs.

## Depois (ver [[Ideias de Features]])
Câmera de voo, biomas por umidade, vegetação instanciada, rios como grafo de drenagem, erosão na GPU.
