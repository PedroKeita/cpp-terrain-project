
---

# 🏔️ cpp-terrain-project: Gerador de Terrenos 3D

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen)]()
[![License](https://img.shields.io/badge/license-MIT-blue)]()
[![C++](https://img.shields.io/badge/C++-17-00599C)]()
[![Doxygen](https://img.shields.io/badge/docs-Doxygen-6A0DAD)]()

<div align="center">
  <img src="images/a-demo-image-.png" alt="Demonstração de Geração de Terreno" width="500"/>
  <p><em>Transforme desenhos 2D em terrenos 3D detalhados</em></p>
</div>

📄 **Read this documentation in English:** [README.md](README.md)

---

## 📖 Visão Geral

O **cpp-terrain-project** é uma aplicação interativa em C++ que converte desenhos 2D em terrenos 3D detalhados, utilizando técnicas avançadas de computação gráfica e métodos numéricos.

Cada pincel tem um significado (cume, vale, planalto, água); os traços viram restrições de altura resolvidas por um sistema esparso screened Poisson, depois enriquecidas com ruído fractal e erosão.

---

## 🎯 Objetivo e Principais Funcionalidades

| Funcionalidade                 | Descrição                                           |
| ------------------------------ | --------------------------------------------------- |
| **🖌️ Pincéis Semânticos**     | Desenhe cumes, vales/rios, planaltos e água, cada um com seu significado |
| **🧮 Solver de Restrições**    | Interpolação screened Poisson transforma traços em encostas naturais |
| **🏔️ Modelagem de Picos**      | Perfis côncavos, com picos e selas variando ao longo de cada cume |
| **🌊 Detalhe Fractal**         | Ruído ridged multifractal e domain warping removem o "traço de caneta" |
| **🎲 Sementes e Variações**    | Mesmo esboço + nova semente = um terreno diferente |
| **💧 Erosão Hidráulica**       | Milhares de gotas de chuva simuladas cavam ravinas e depositam sedimentos; o slider "Erosion" controla a idade do terreno |
| **⚙️ Nível do Mar**            | Rios e água desenhados continuam escavados; um mar plano inunda tudo abaixo do nível do mar |
| **🎭 Visualização 3D**         | Renderização OpenGL com o viewer do Libigl |

---

## 📦 Bibliotecas Necessárias

| Biblioteca | Versão Mínima | Finalidade                                | Comando de Instalação            |
| ---------- | ------------- | ----------------------------------------- | -------------------------------- |
| Eigen3     | 3.4+          | Álgebra linear e solvers esparsos         | `sudo apt install libeigen3-dev` |
| Qt5 / Qt6  | 5.15+ / 6.0+  | Interface gráfica (qualquer um funciona)  | `sudo apt install qt6-base-dev`  |
| Libigl     | Submódulo Git | Processamento e visualização de malhas 3D | Incluído via submódulo           |
| CMake      | 3.16+         | Sistema de build                          | `sudo apt install cmake`         |

---

## 📁 Estrutura do Projeto

```bash
cpp-terrain-project/
├── include/terrain-generator/
│   ├── ConstraintSolver.h
│   ├── DistanceTransform.h
│   ├── HydraulicErosion.h
│   ├── LayeredTerrain.h
│   ├── MainWindow.h
│   ├── NoiseFields.h
│   ├── PaintWidget.h
│   ├── PerlinNoise.h
│   ├── ShowTerrain.h
│   ├── SketchLayers.h
│   ├── TerrainFilters.h
│   └── TerrainGenerator.h
├── src/
│   ├── core/
│   │   ├── ConstraintSolver.cpp    # screened Poisson with height constraints
│   │   ├── DistanceTransform.cpp   # exact linear-time EDT
│   │   ├── HydraulicErosion.cpp    # droplet-based erosion
│   │   ├── LayeredTerrain.cpp      # sketch layers -> heightmap
│   │   ├── NoiseFields.cpp         # fBm, ridged noise, domain warp
│   │   ├── PerlinNoise.cpp
│   │   ├── TerrainFilters.cpp      # smoothing & soft erosion
│   │   └── TerrainGenerator.cpp    # gradient-field Poisson reconstruction
│   └── gui/
│       ├── MainWindow.cpp
│       ├── ShowTerrain.cpp
│       └── PaintWidget.cpp
├── tests/               # GoogleTest suite
├── external/libigl/
├── docs/doxygen/
├── .github/workflows/
├── CMakeLists.txt
├── Doxyfile
├── main.cpp
├── README.md
└── README_BR.md
```

---

## 🖼️ Antes e Depois: Transformação Visual

### Entrada: Desenho 2D

![2D](images/before-convert.png)

### Saída: Terreno 3D

![3D](images/after-convert.png)

#### Com malha 3D

![3D\_mesh](images/after-convert-malha3D.png)

---

## 🎮 Controles da Aplicação

### 🖌 Interface de Desenho

| Controle                    | Ação                   | Descrição               |
| --------------------------- | ---------------------- | ----------------------- |
| Clique esquerdo + Arrastar  | Desenhar terreno       | Criação de montanhas    |
| Slider de Tamanho do Pincel | Ajustar espessura      | Intervalo de 1px a 20px |
| Botão Clear                 | Limpar tela            | Novo desenho            |
| Generate 3D Terrain         | Processar e visualizar | Abre o visualizador 3D  |

---

### 🧊 Controles do Visualizador 3D (Libigl)

| Tecla / Controle | Ação            | Efeito                    |
| ---------------- | --------------- | ------------------------- |
| Arrastar mouse   | Rotacionar cena | Orbitar terreno           |
| Scroll           | Zoom            | Aproximar / afastar       |
| Shift + Arrastar | Pan             | Mover câmera              |
| L, l             | Wireframe       | Alternar modo             |
| F, f             | Faces           | Alternar renderização     |
| O, o             | Projeção        | Ortográfica / Perspectiva |
| S, s             | Sombras         | Iluminação                |
| T, t             | Preenchimento   | Faces sólidas/transp.     |
| Z                | Reset           | Câmera padrão             |
| [ , ]            | Modo rotação    | Tipo de controle          |
| < , >            | Modelo          | Alternar modelos          |
| ESC              | Sair            | Fechar aplicação          |

---

## 🧩 Compilação a partir do Código-Fonte

### 🛠️ Passos de Compilação

#### 1️⃣ Clonar o Repositório

```bash
git clone --recursive https://github.com/PedroKeita/cpp-terrain-project.git
cd cpp-terrain-project
```

#### 2️⃣ Configurar o Build

```bash
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
```

#### 3️⃣ Compilar

```bash
make -j$(nproc)
```

#### 4️⃣ Executar

```bash
./cpp-terrain-project
```

### 🧪 Rodando os Testes
A biblioteca do núcleo (`terrain_core`) depende apenas do Eigen, então os testes compilam sem Qt.
Eigen e GoogleTest são baixados automaticamente se não estiverem instalados.
```bash
cmake -S . -B build -DTERRAIN_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

---

## 📓 Documentação

### 📚 Referência da API

Documentação gerada automaticamente:
[https://pedrokeita.github.io/cpp-terrain-project/](https://pedrokeita.github.io/cpp-terrain-project/)

### 🔧 Gerar Documentação Localmente

```bash
sudo apt install doxygen graphviz
doxygen Doxyfile
xdg-open docs/doxygen/html/index.html
```
---


