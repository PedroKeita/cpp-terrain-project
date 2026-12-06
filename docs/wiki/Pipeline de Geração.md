---
tags: [terrain, algoritmo]
updated: 2026-12-05
---

# Pipeline de Geração

Voltar: [[00 - Index]] · Código: `src/generation/LayeredTerrain.cpp` · Ver: [[Arquitetura]], [[Referências de Pesquisa]]

```mermaid
flowchart TD
    A[SketchLayers 256²] --> B[buildConstraints]
    B --> C[solveConstrainedSurface<br/>screened Poisson]
    C --> D[sharpenPeaks<br/>rel^k]
    D --> E[domainWarp]
    E --> F[addDetail<br/>ridged + plains fBm]
    F --> G[hydraulicErosion<br/>gotas]
    G --> H[applySoftErosion]
    H --> I[enforceLowFeatures<br/>rios/água]
    I --> J[clamp ao nível do mar]
```

## 1. Restrições (`buildConstraints`)
Cada camada vira alvo de altura + peso (`kConstraintWeight = 50 × cobertura`).
Prioridade em sobreposição: `ridge < plateau < valley < water`.
- **Cume:** `peak × (1 − var + var × perfil)`, perfil = fBm de baixa frequência → picos e selas ao longo do traço.
- **Planalto:** `plateauHeight` (45) · **Vale:** `valleyHeight` (−4) · **Água:** `waterDepth` (−15).

## 2. Solver (`ConstraintSolver`)
Minimiza `Σ|∇z|² + Σ wᵢ(zᵢ − tᵢ)² + ε Σ(z − base)²`
→ sistema SPD `(−L + W + εI) z = W t + ε·base`, resolvido com `SimplicialLDLT`.
- `ε = 1 / mountainSpread²` → as montanhas decaem até a planície em ~`mountainSpread` células.
- Por que screened (com ε)? Sempre SPD (mesmo sem traços) e controla a "largura" das montanhas.

## 3. Agudeza de pico (`sharpenPeaks`)
`base + range × rel^peakSharpness` (padrão 1.8) → encostas côncavas, picos agudos. Desligado em planaltos.
Sem isso, cristas próximas viravam um "bloco" (visto nas prévias da Fase 1).

## 4. Domain warp
Desloca a amostragem por fBm (±5 células) → tira o aspecto de "traço de caneta".

## 5. Detalhe
`ridgedFbm` (5 oitavas) × altura relativa × (1 − 0.85 × planalto) + fBm suave nas planícies.

## 6. Erosão hidráulica (`HydraulicErosion`)
Algoritmo de gotas (Beyer 2015). Densidade = gotas/célula (padrão 1.0 → 65k gotas em 256²).
- Gotas **aceleram na descida** (`speed² − Δh·g`) — várias implementações populares têm o sinal invertido.
- Gotas somem abaixo do nível do mar (`stopBelow`) → evita costa serrilhada.

## 7–9. Pós-processamento
Erosão suave (2 passes) → **re-impõe vales/água** (sedimento não pode entupir rio desenhado) → `max(z, seaLevel)` = mar plano.

## Parâmetros (`LayeredParams`)
| Parâmetro | Padrão | Efeito |
|---|---|---|
| `seed` | 12345 | Variação determinística |
| `peakHeight` | 100 | Altura nominal dos cumes |
| `mountainSpread` | 18 | Largura das montanhas (células!) |
| `peakSharpness` | 1.8 | Concavidade das encostas |
| `warpAmplitude` | 5 | Deslocamento do warp (células!) |
| `detailAmplitude` | 28 | Força do ruído ridged |
| `erosionDensity` | 1.0 | Gotas por célula |

> Comprimentos (`mountainSpread`, `warpAmplitude`, frequências, raio/vida das gotas) estão em
> **células de um mapa de 256** e são escalados pela resolução real → mesmo formato em 128² ou 1025².

## Desempenho medido (-O2, MinGW, esboço simples)
| Tamanho | Tempo total | Observação |
|---|---|---|
| 257² | 0,25 s | Solver direto (LDLT) |
| 513² | 3,2 s | Erosão domina |
| 1025² | 6,7 s | Erosão em grade 512² + solver cascádico (era ~60 s) |

- Erosão acima de `maxErosionSize` (512): roda numa grade reamostrada e só a **diferença** é ampliada.
- Solver acima de 320²: cascádico (grade/2 → chute inicial → CG). Ver [[Decisões]].
