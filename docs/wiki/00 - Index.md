---
tags: [terrain, moc]
aliases: [Home, MOC]
updated: 2026-12-05
---

# 🏔️ cpp-terrain-project — Índice

> Mapa de conteúdo (MOC) do projeto. Abra a pasta `docs/wiki/` como vault no Obsidian
> (ou adicione-a a um vault existente) para navegar pelos links e pelo grafo.

## O que é
Aplicação C++/Qt que transforma um **esboço 2D semântico** (cumes, vales, planaltos, água)
em um **terreno 3D** ao vivo: restrições → solver screened Poisson → ruído fractal →
erosão hidráulica → viewport OpenGL embutida.

## Notas
| Nota | Para quê |
|---|---|
| [[Arquitetura]] | Módulos, dependências e fluxo de dados |
| [[Pipeline de Geração]] | Cada etapa do algoritmo, parâmetros e porquês |
| [[Roadmap]] | Fases concluídas e próximas |
| [[Plano de Refatoração]] | Dívidas técnicas encontradas, priorizadas |
| [[Ideias de Features]] | Ideias inovadoras para evoluir o produto |
| [[Ferramentas e Qualidade]] | CI, lint, sanitizers, cobertura, profiling |
| [[Referências de Pesquisa]] | Papers e docs que embasam o projeto |
| [[Decisões]] | Registro de decisões técnicas (estilo ADR) |
| [[Problemas Conhecidos]] | Riscos e pendências abertas |
| [[Diário de Desenvolvimento]] | Observações e problemas registrados ao longo do desenvolvimento |
| [[Glossário]] | Termos usados no código e nas notas |

## Estado atual (2026-12-05)
- Núcleo (`terrain_core`): 40 testes GoogleTest passando, sem warnings em `-Wall -Wextra`.
- App Qt: compilado e testado com Qt 6.12.1. Interface redesenhada (temas escuro e claro); próxima fase: cenário. Ver [[Diário de Desenvolvimento]].
- Branch de trabalho: `develop`.
