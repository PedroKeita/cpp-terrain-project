---
tags: [terrain, refatoracao, divida-tecnica]
updated: 2026-12-05
---

# Plano de Refatoração

Voltar: [[00 - Index]] · Ver: [[Arquitetura]], [[Ferramentas e Qualidade]]

Prioridade: 🔴 alta · 🟡 média · 🟢 baixa. Cada item diz **o problema**, **onde está** e **o que fazer**.

## R1 — Independência de resolução
**Prioridade:** 🔴 · ✅ **Feito** (`b4d359b`): comprimentos em "células de referência" (mapa de 256), teste `ShapeIsIndependentOfResolution`.
**Problema:** `mountainSpread`, `warpAmplitude`, `kDetailFrequency`, `kWarpFrequency`, `kRidgeProfileFreq`
e o raio da erosão estão **em células**. Gerar em 512² ou 1024² muda o visual (montanhas 2–4× mais estreitas, ruído mais fino).
**Onde:** `src/generation/LayeredTerrain.cpp`, `HydraulicErosion.h`.
**Fazer:** expressar tudo em **unidades de mundo** (fração do lado do mapa) e converter para células
dentro do pipeline (`cells = worldUnits × size`). Teste: gerar em 128² e 256², reduzir o maior para 128² e comparar (erro baixo).
**Desbloqueia:** exportação em alta resolução ([[Roadmap#Fase 4 — Exportação e produtividade]]).

## R2 — `PerlinNoise` const e thread-safe
**Prioridade:** 🟡 · ✅ **Const + copiável feito** (`40025e6`). Falta: paralelizar os laços.
**Problema:** `noise()`/`octaveNoise()` não são `const` e a classe não é copiável → impede paralelizar (`#pragma omp parallel for`) e obriga passar `PerlinNoise&` mutável.
**Fazer:** marcar métodos `const` (eles só leem `p`), permitir cópia/move. Depois paralelizar os laços por pixel de `addDetail`, `domainWarp`, `buildConstraints`.

## R3 — Código sem uso
**Prioridade:** 🟡
- `DistanceTransform` — sem uso desde a Fase 1. **Opção A:** usar (ex.: largura de rio proporcional à distância da nascente, faixa de areia pela distância à água). **Opção B:** remover.
- `TerrainGenerator` (Poisson de gradientes) — sem uso. Útil para um futuro pincel de "inclinação/gradiente". Decidir e registrar em [[Decisões]].
- `adaptiveSmooth` — sem uso.
- `tests/TerrainFiltersTest.cpp` ainda testa `adaptiveSmooth`.

## R4 — Constantes "mágicas" do pipeline viram presets
**Prioridade:** 🟡
**Problema:** pesos e frequências são `constexpr` internos (`kConstraintWeight`, `kPlateauDetailDamping`...). Não dá para ajustar pela UI nem salvar.
**Fazer:** mover para `LayeredParams` (com validação) + **presets** ("Alpes", "Mesa desértica", "Ilhas"). Base para salvar projeto.

## R5 — `buildConstraints` calcula fBm para todos os pixels
**Prioridade:** 🟢
Só precisa onde `ridge > 0`. Ganho pequeno, mas trivial.

## R6 — Solver: reaproveitar fatoração / multigrid
**Prioridade:** 🟡 · ✅ **Parcial** (`5b08769`): solver cascádico acima de 320² (ver [[Decisões#D9 — Solver cascádico para mapas grandes]]). Multigrid completo continua opção.
Hoje cada geração refatora a matriz (~0,15 s). A estrutura de `−L + εI` não muda; só a diagonal `W` muda.
**Opções:** (a) `analyzePattern` uma vez + `factorize` por geração; (b) **multigrid V-cycle** (escala para 1024², ver [[Referências de Pesquisa#Solvers]]); (c) solver em GPU (compute shader).

## R7 — `PaintWidget`: custo do redesenho
**Prioridade:** 🟢
`rebuildDisplay()` recompõe 4 camadas pixel a pixel a cada soltar de mouse e a **cada movimento com borracha**.
**Fazer:** recompor só o retângulo sujo (`QRect` do traço), ou usar `QPainter` com `CompositionMode` sobre máscaras ARGB.

## R8 — Estilo da UI fora do código
**Prioridade:** 🟢
O stylesheet (~120 linhas) está numa string em `MainWindow.cpp`. Mover para `resources/style.qss` + `.qrc`.

## R9 — Shaders em arquivos
**Prioridade:** 🟢
`TerrainShaders.h` usa raw strings. Mover para `shaders/*.glsl` em `.qrc` → edição com syntax highlight e validação por `glslangValidator` na CI.

## R10 — Higiene do repositório
**Prioridade:** 🟢 · ✅ **Parcial**: `.gitattributes` e `.idea` fora do git (`2940954`); CI criada (`061fa4a`). Falta: fixar o Doxyfile, prints novos.
- Adicionar `.gitattributes` (`* text=auto eol=lf`) → acaba com os warnings LF/CRLF.
- `.idea/.gitignore` está versionado — remover `.idea/` do git.
- `docs.yml` roda em `develop` e faz `sed` no `Doxyfile` em tempo de CI → fixar o Doxyfile no repo.
- README: imagens antigas (pré-Fase 1).

## Ordem sugerida
1. [[Problemas Conhecidos|Validar build do app]] → 2. R10 + CI → 3. R1 → 4. R2 → 5. R4 → 6. R3 → 7. R6.
