
# 🏔️ cpp-terrain-project: 3D Terrain Generator

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen)]()
[![License](https://img.shields.io/badge/license-MIT-blue)]()
[![C++](https://img.shields.io/badge/C++-17-00599C)]()
[![Doxygen](https://img.shields.io/badge/docs-Doxygen-6A0DAD)]()

<div align="center">
  <img src="images/a-demo-image-.png" alt="Terrain Generation Demo" width="500"/>
  <p><em>Transform 2D sketches into detailed 3D terrains</em></p>
</div>

📄 Leia esta documentação em Português: [README_BR.md](README_BR.md)

---

## 📖 Overview

**cpp-terrain-project** is an interactive C++ application that converts 2D drawings into detailed 3D terrains using advanced computer graphics and numerical methods. Each brush has a meaning (ridge, valley, plateau, water); strokes become height constraints solved with a sparse screened Poisson system, then enriched with fractal noise and erosion.

### 🎯 Purpose & Key Features

| Feature | Description |
|---------|-------------|
| **🖌️ Semantic Brushes** | Paint ridges, valleys/rivers, plateaus and water, each with its own meaning |
| **🧮 Constraint Solver** | Screened Poisson interpolation turns strokes into smooth, natural slopes |
| **🏔️ Peak Shaping** | Concave mountain profiles with peaks and saddles varying along each ridge |
| **🌊 Fractal Detail** | Ridged multifractal noise and domain warping remove the "pen stroke" look |
| **🎲 Seeds & Variations** | Same sketch + new seed = a different terrain |
| **💧 Hydraulic Erosion** | Thousands of simulated raindrops carve gullies and deposit sediment; an "Erosion" slider controls terrain age |
| **⚙️ Sea Level** | Drawn rivers and water stay carved; a flat sea floods everything below sea level |
| **🎭 Live 3D View** | Embedded OpenGL 3.3 viewport with slope/height texturing, sun lighting, fog and water; updates as you draw |

### 📦 Required Libraries
| Library | Minimum Version | Purpose                                | Installation Command             |
| ------- | --------------- | -------------------------------------- | -------------------------------- |
| Eigen3  | 3.4+            | Linear algebra & sparse solvers        | `sudo apt install libeigen3-dev` |
| Qt5 / Qt6 | 5.15+ / 6.0+  | Graphical user interface (either works) | `sudo apt install qt6-base-dev`  |
| CMake   | 3.16+           | Build system                           | `sudo apt install cmake`         |


## 📁 Project Structure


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
│   ├── SketchLayers.h
│   ├── TerrainFilters.h
│   ├── TerrainGenerator.h
│   ├── TerrainMesh.h
│   └── TerrainView.h
├── src/
│   ├── core/
│   │   ├── ConstraintSolver.cpp    # screened Poisson with height constraints
│   │   ├── DistanceTransform.cpp   # exact linear-time EDT
│   │   ├── HydraulicErosion.cpp    # droplet-based erosion
│   │   ├── LayeredTerrain.cpp      # sketch layers -> heightmap
│   │   ├── NoiseFields.cpp         # fBm, ridged noise, domain warp
│   │   ├── PerlinNoise.cpp
│   │   ├── TerrainFilters.cpp      # smoothing & soft erosion
│   │   ├── TerrainGenerator.cpp    # gradient-field Poisson reconstruction
│   │   └── TerrainMesh.cpp         # heightmap -> GPU mesh
│   └── gui/
│       ├── MainWindow.cpp
│       ├── PaintWidget.cpp
│       ├── TerrainShaders.h        # GLSL 330 shaders
│       └── TerrainView.cpp         # embedded OpenGL viewport
├── tests/               # GoogleTest suite
├── docs/doxygen/        # document generated
├── .github/workflows/   # CI/CD (docs.yml)
├── CMakeLists.txt
├── Doxyfile
├── main.cpp
├── README_BR.md
└── README.md
```

## 🖼️ Before & After: Visual Transformation

### Input: 2D Drawing

![2D](images/before-convert.png)

### Output: 3D Terrain

![3D](images/after-convert.png)

#### **With 3D mesh**

![3D_mesh](images/after-convert-malha3D.png)

## 🎮 Application Controls
### 🖌 Drawing Interface
| Control             | Action               | Description            |
| ------------------- | -------------------- | ---------------------- |
| Brush buttons       | Pick a feature       | Ridge, Valley / River, Plateau, Water, Eraser |
| Left-click + Drag   | Paint with the brush | Each brush has its own layer |
| Size slider         | Adjust thickness     | 1px to 40px range      |
| Erosion slider      | Terrain age          | 0x to 3.0x droplets per cell |
| New Seed            | New variation        | Same sketch, different terrain |
| Clear Button        | Reset canvas         | Start new drawing      |
| Generate 3D Terrain | Process & visualize  | Updates the 3D view    |

### 🧊 3D View Controls

| Control           | Action                  |
| ----------------- | ----------------------- |
| Left-drag         | Orbit around terrain    |
| Right-drag        | Pan                     |
| Mouse wheel       | Zoom in/out             |
| Double-click      | Reset camera            |
| Sun slider        | Rotate light direction  |
| Live preview      | Regenerate after each stroke |

## 🧩 Building from Source

### 🛠️ Compilation Steps

#### **1️⃣ Clone Repository**

```bash 
git clone https://github.com/PedroKeita/cpp-terrain-project.git
cd cpp-terrain-project
```

#### **2️⃣ Configure Build**
```bash
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
```

#### **3️⃣ Compile**
```bash
make -j$(nproc)
```

#### **4️⃣ Run Application**
```bash
./cpp-terrain-project
```

### 🧪 Running Tests
The core library (`terrain_core`) depends only on Eigen, so tests build without Qt.
Eigen and GoogleTest are fetched automatically if not installed.
```bash
cmake -S . -B build -DTERRAIN_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

## 📓 Documentation

### 📚 API Reference
Full auto-generated documentation available at:
https://pedrokeita.github.io/cpp-terrain-project/

### 🔧 Generate Docs Locally
```bash
sudo apt install doxygen graphviz
doxygen Doxyfile
xdg-open docs/doxygen/html/index.html
```

