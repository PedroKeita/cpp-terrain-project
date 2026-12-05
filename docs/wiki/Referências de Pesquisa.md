---
tags: [terrain, pesquisa, referencias]
updated: 2026-12-05
---

# Referências de Pesquisa

Voltar: [[00 - Index]] · Usado em: [[Pipeline de Geração]], [[Ideias de Features]]

## Visão geral
- **Galin et al., "A Review of Digital Terrain Modeling"** — CGF 38(2), Eurographics 2019 (STAR). Panorama de procedural, simulação e por exemplos. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Galin19CGF.pdf) · [EG](https://diglib.eg.org/handle/10.1111/cgf13657)
  → **Ler primeiro.** Mapa de todas as técnicas abaixo.

## Autoria por esboço
- **Gain, Marais, Straßer, "Terrain Sketching"** — I3D 2009. Curvas de silhueta, espinha e contorno para montanhas e rios/cânions. [PDF](https://pubs.cs.uct.ac.za/id/eprint/516/1/terrsketch.pdf)
  → Inspiração para o "pincel de silhueta" e para editar no 3D.
- **Génevaux et al., "Terrain Generation Using Procedural Models Based on Hydrology"** — ToG 2013. Rede de rios completa a partir de um esboço dos rios principais. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Genevaux13ToG.pdf)
  → Base para "rede de drenagem" e rios hierárquicos.
- **Heightfield authoring com Poisson + multigrid na GPU** (Guérin et al. 2022): restrições de Dirichlet, tempo real até 1024². [PDF](https://people.cs.uct.ac.za/~Jgain/wp-content/papercite-data/pdf/guerin2022.pdf)
  → Muito próximo do nosso `ConstraintSolver`; caminho para escalar.

## Erosão
- **Beyer, "Implementation of a method for hydraulic erosion"** (2015) — base do `HydraulicErosion`.
- **Mei, Decaudin, Hu, "Fast Hydraulic Erosion Simulation and Visualization on GPU"** — 2007. Água rasa com *pipe model*, interativo. Discussão/implementação: [gamedev.net — compute shaders](https://www.gamedev.net/blogs/entry/2277785-real-time-hydraulic-erosion-using-compute-shaders-opengl)
- **Šťava et al., "Interactive Terrain Modeling Using Hydraulic Erosion"** — SCA 2008. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Stava08SCA.pdf)
- **Cordonnier et al., "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion"** — CGF 2016. Mapa de soerguimento + *stream power law* → cordilheiras e drenagem plausíveis. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Cordonier16CGF.pdf) · [HAL](https://hal.archives-ouvertes.fr/hal-01262376)
- Extensões recentes: erosão 3D multicamada (VMV 2024) [PDF](https://diglib.eg.org/bitstream/handle/10.2312/vmv20241211/vmv20241211.pdf); erosão hidráulica + eólica com vegetação em tempo real (2025) [PDF](https://scitepress.org/Papers/2025/131121/131121.pdf).

## Solvers
- Multigrid adaptativo (Kazhdan/JHU, C++): [AdaptiveMG](https://www.cs.jhu.edu/~misha/Code/AdaptiveMG)
- Multigrid Poisson (IPOL, com implementação de referência): [artigo](https://ipol.im/pub/art/2018/228/article.pdf)
- Goodnight et al. 2003 — multigrid em GPU: [PDF](https://www.cs.jhu.edu/~misha/ReadingSeminar/Papers/Goodnight03.pdf)

## IA
- **Guérin et al., "Interactive Example-Based Terrain Authoring with cGANs"** — SIGGRAPH Asia 2017. Esboço de rios/vales/cumes → terreno. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Guerin17ToG.pdf) · [blog](https://perso.liris.cnrs.fr/eguerin/new/blog/interactive-example-based-terrain-authoring-with-conditional-generative-adversarial-networks/)
- **StyleDEM** (Perche et al., CGF 2023) — GAN com autoria por estilo. [PDF](https://www.cs.purdue.edu/homes/bbenes/papers/Perche23CGF.pdf)
- **Terrain Diffusion Network** (AAAI 2024) — difusão guiada por esboço de rios/cumes/bacias. [arXiv](https://ar5iv.labs.arxiv.org/html/2308.16725) · [AAAI](https://ojs.aaai.org/index.php/AAAI/article/view/29150)
- **Earthbender** (MIG 2025) — Stable Diffusion + ControlNet com esboço semântico multicanal; supera Pix2PixHD. [PDF](https://cgvr.cs.uni-bremen.de/papers/mig2025/earthbender-paper.pdf)
- **TerraFusion** (2025) — geometria + textura com difusão latente. [arXiv](https://arxiv.org/pdf/2505.04050)
  → Nossas camadas semânticas já são o formato de entrada desses modelos.

## Exportação para engines
- **Unity:** recomenda RAW 16-bit em tons de cinza; ordem de bytes importa; opção de inverter vertical. [Docs](https://docs.unity3d.com/Manual/terrain-Heightmaps.html)
- **Unreal:** aceita PNG 16-bit em tons de cinza e r16 (preferido; assume quadrado). Altura mapeada no intervalo −256..255,992 (escala Z). [Import/Export](https://dev.epicgames.com/documentation/en-us/unreal-engine/importing-and-exporting-landscape-heightmaps-in-unreal-engine) · [Technical Guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-technical-guide-in-unreal-engine)
  → Usar tamanhos recomendados pelo Unreal (ex.: 1009², 2017²) — conferir a tabela do Technical Guide.
