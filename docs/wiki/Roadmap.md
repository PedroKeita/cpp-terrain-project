---
tags: [terrain, roadmap]
updated: 2026-12-05
---

# Roadmap

Voltar: [[00 - Index]] · Ver: [[Ideias de Features]], [[Plano de Refatoração]]

## ✅ Concluído
| Fase | Conteúdo | Commits (develop) |
|---|---|---|
| 0 — Base | Pipeline extraído para `terrain_core`, EDT O(n), **fix do solver de Poisson** (correlação 0,01 → >0,95), GoogleTest, Qt5/Qt6 | `b787d41`…`9524cc4` |
| 1 — Pincéis semânticos | Cume/Vale/Planalto/Água/Borracha, screened Poisson, ridged noise, warp, seed, remoção do OpenCV | `3f83675`…`cf1e605` |
| 2 — Erosão | Erosão hidráulica por gotas, slider "Erosion", geração em thread | `a16a209`…`69c7333` |
| 3 — Viewport | `QOpenGLWidget` + shaders, tela dividida, prévia ao vivo, remoção libigl/GLFW/glad | `bdb8d32`…`e5fa4e8` |

## 🔜 Próximo: validação (bloqueante)
- [ ] Compilar o app (Qt) e rodar — a interface nunca foi compilada. Ver [[Problemas Conhecidos]].
- [x] CI de build + testes + sanitizers + build do app em Qt 5.15 e 6.7 (`.github/workflows/ci.yml`) — **o primeiro push na develop vai validar a compilação da interface**.

## Fase 4 — Exportação e produtividade
- [x] Exportar heightmap **PNG 16-bit**, **RAW 16-bit** (Unity), **PGM 16-bit** e **OBJ**, em 257/513/1025 (`562fd8e`, `6bb7a24`).
- [ ] Salvar/abrir projeto (camadas + parâmetros + seed) em JSON + PNGs.
- [ ] Desfazer/refazer no canvas (pilha de snapshots das máscaras).
- [x] Resolução de exportação maior — R1 + erosão em grade limitada + solver cascádico: 1025² em ~6,7 s (era ~60 s).

## Fase 5 — Documentação
- [ ] READMEs com novos prints/GIFs.

## Depois (ver [[Ideias de Features]])
Câmera de voo, biomas por umidade, vegetação instanciada, rios como grafo de drenagem, erosão na GPU.
