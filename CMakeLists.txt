cmake_minimum_required(VERSION 3.16)
project(cpp-terrain-project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TERRAIN_BUILD_APP   "Build the Qt desktop application" ON)
option(TERRAIN_BUILD_TESTS "Build unit tests (GoogleTest)"     ON)

include(FetchContent)
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)  # allow FetchContent_Populate for header-only Eigen
endif()

# -----------------------------------------------------------------------------
# Eigen: use system package if available, otherwise fetch (header-only)
# -----------------------------------------------------------------------------
find_package(Eigen3 3.3 QUIET NO_MODULE)
if(NOT TARGET Eigen3::Eigen)
    message(STATUS "Eigen3 not found - fetching")
    FetchContent_Declare(eigen
        GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
        GIT_TAG        3.4.0
        GIT_SHALLOW    TRUE)
    FetchContent_GetProperties(eigen)
    if(NOT eigen_POPULATED)
        FetchContent_Populate(eigen)
    endif()
    add_library(Eigen3::Eigen INTERFACE IMPORTED)
    set_target_properties(Eigen3::Eigen PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${eigen_SOURCE_DIR}")
endif()

# -----------------------------------------------------------------------------
# Core library (GUI-independent, depends only on Eigen)
# -----------------------------------------------------------------------------
add_library(terrain_core STATIC
    src/core/ConstraintSolver.cpp
    src/core/Decorations.cpp
    src/core/DistanceTransform.cpp
    src/core/FirstPerson.cpp
    src/core/HeightmapExport.cpp
    src/core/HydraulicErosion.cpp
    src/core/LayeredTerrain.cpp
    src/core/MaterialSimulation.cpp
    src/core/MaterialWorld.cpp
    src/core/NoiseFields.cpp
    src/core/PerlinNoise.cpp
    src/core/Sculpt.cpp
    src/core/TerrainFilters.cpp
    src/core/TerrainGenerator.cpp
    src/core/TerrainMesh.cpp
)
target_include_directories(terrain_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(terrain_core PUBLIC Eigen3::Eigen)
if(WIN32)
    target_compile_definitions(terrain_core PUBLIC NOMINMAX)
endif()

# -----------------------------------------------------------------------------
# Desktop application (Qt5 or Qt6, embedded OpenGL 3.3 view)
# -----------------------------------------------------------------------------
if(TERRAIN_BUILD_APP)
    set(CMAKE_AUTOMOC ON)

    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
    if(QT_VERSION_MAJOR EQUAL 6)
        # Qt6 moved QOpenGLWidget/QOpenGLShaderProgram out of Widgets/Gui
        find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets Svg)
        set(TERRAIN_QT_LIBS Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Svg)
    else()
        find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets Svg)
        set(TERRAIN_QT_LIBS Qt5::Widgets Qt5::Svg)
    endif()

    add_executable(cpp-terrain-project
        main.cpp
        src/gui/Icons.cpp
        src/gui/Icons.h
        src/gui/MainWindow.cpp
        src/gui/MainWindowUi.cpp
        src/gui/PaintWidget.cpp
        src/gui/TerrainView.cpp
        src/gui/TerrainViewWalk.cpp
        src/gui/TerrainViewSculpt.cpp
        src/gui/TerrainShaders.h
        src/gui/Theme.cpp
        src/gui/Theme.h
        src/gui/UiConstants.h
        include/terrain-generator/MainWindow.h
        include/terrain-generator/PaintWidget.h
        include/terrain-generator/TerrainView.h
    )
    target_link_libraries(cpp-terrain-project PRIVATE terrain_core ${TERRAIN_QT_LIBS})
endif()

# -----------------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------------
if(TERRAIN_BUILD_TESTS)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
        GIT_SHALLOW    TRUE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_executable(terrain_tests
        tests/ConstraintSolverTest.cpp
        tests/DecorationsTest.cpp
    tests/DistanceTransformTest.cpp
    tests/FirstPersonTest.cpp
        tests/HeightmapExportTest.cpp
        tests/HydraulicErosionTest.cpp
        tests/LayeredTerrainTest.cpp
        tests/MaterialSimulationTest.cpp
        tests/MaterialWorldTest.cpp
        tests/NoiseFieldsTest.cpp
        tests/PerlinNoiseTest.cpp
        tests/SculptTest.cpp
        tests/TerrainFiltersTest.cpp
        tests/TerrainGeneratorTest.cpp
        tests/TerrainMeshTest.cpp
    )
    target_link_libraries(terrain_tests PRIVATE terrain_core GTest::gtest_main)
    if(MINGW)
        # Bundle the runtime so tests never load a mismatched libstdc++/winpthread
        # DLL from PATH (e.g. the copies shipped with Git for Windows).
        target_link_options(terrain_tests PRIVATE -static)
    endif()
    include(GoogleTest)
    gtest_discover_tests(terrain_tests)
endif()
