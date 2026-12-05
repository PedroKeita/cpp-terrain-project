---
tags: [terrain, ideias, produto]
updated: 2026-12-05
---

# Ideias de Features

Voltar: [[00 - Index]] · Ver: [[Roadmap]], [[Referências de Pesquisa]]

Esforço: S (horas) · M (1–2 dias) · L (semana+). Impacto: ⭐ a ⭐⭐⭐.

## Autoria (o "desenhar")
| Ideia | Esforço | Impacto | Nota |
|---|---|---|---|
| **Pincel de pressão/altura** com tablet (`QTabletEvent`) | S | ⭐⭐ | Pressão → peso/altura da restrição |
| **Altura por traço** (cumes com alturas diferentes, ex.: segurar Shift + scroll) | S | ⭐⭐⭐ | Hoje todo cume mira em `peakHeight` |
| **Pincel de silhueta** — desenhar o perfil lateral da montanha | L | ⭐⭐⭐ | Gain et al. 2009 "Terrain Sketching" |
| **Editar direto no 3D** (raycast no terreno e pintar restrições) | M | ⭐⭐⭐ | Fecha o ciclo desenho↔3D |
| **Stamps/carimbos** (vulcão, cratera, cânion) | M | ⭐⭐ | Kernels somados após o solver |
| **Importar mapa real** (DEM/GeoTIFF) como base ou referência | M | ⭐⭐ | |

## Simulação (o "parecer real")
| Ideia | Esforço | Impacto | Nota |
|---|---|---|---|
| **Rede de drenagem** (fluxo acumulado D8) → desenhar rios automaticamente onde a água se junta | M | ⭐⭐⭐ | Visual de "mapa vivo" |
| **Stream power erosion** (escala de cordilheira) | L | ⭐⭐⭐ | Cordonnier et al. 2016 |
| **Erosão térmica** com ângulo de repouso real (talus) | S | ⭐⭐ | Substitui `applySoftErosion` |
| **Erosão por água rasa na GPU** (pipe model) | L | ⭐⭐⭐ | Mei et al. 2007 → tempo real |
| **Biomas por umidade/temperatura** (distância de rios, altitude, face ao sol) | M | ⭐⭐⭐ | Shader de splat por bioma |
| **Estratos de rocha** (camadas coloridas aparecendo nas encostas) | S | ⭐⭐ | Só shader |

## Visual (o "uau")
| Ideia | Esforço | Impacto |
|---|---|---|
| Sombras (shadow map do sol) | M | ⭐⭐⭐ |
| Água animada (normal map rolando, espuma na costa) | M | ⭐⭐ |
| Vegetação instanciada (árvores em floresta, rochas) | M | ⭐⭐⭐ |
| Céu + ciclo dia/noite (o slider do sol já existe) | S | ⭐⭐ |
| **Modo voo/caminhada** (câmera em 1ª pessoa) — já existiu branch `feature/first-person-cam` | S | ⭐⭐ |
| **Timelapse da erosão** (animar as gotas cavando) | M | ⭐⭐⭐ |

## Inovação de verdade (diferencial)
- **Sketch → terreno com IA** (cGAN/diffusion condicionado nas camadas semânticas): as camadas que já
  temos são exatamente a entrada que os papers usam (cumes/rios/bacias). Pipeline híbrido: o solver
  atual dá a estrutura, o modelo adiciona detalhe aprendido de DEMs reais. Ver [[Referências de Pesquisa#IA]].
- **"Terreno a partir de um mapa de fantasia"**: importar a imagem de um mapa de RPG, segmentar
  (montanhas/rios/mar) para as camadas e gerar o 3D.
- **Multiplayer de desenho** (duas pessoas pintando o mesmo mundo) — divertido, mas L.

## Utilidade (o "uso real")
- Exportar para **Unity** (RAW 16-bit) e **Unreal** (PNG 16-bit / r16) + OBJ/GLB para Blender.
- **CLI/headless**: `terrain-cli sketch.json -o out.png --size 1024` (o núcleo já é independente de Qt).
- Biblioteca de projetos com miniaturas.
