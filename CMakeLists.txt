cmake_minimum_required(VERSION 3.16)
project(cpp-terrain-project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TERRAIN_BUILD_APP   "Build the Qt desktop application" ON)
option(TERRAIN_BUILD_TESTS "Build unit tests (GoogleTest)"     ON)
option(TERRAIN_COVERAGE    "Instrument core and tests for gcov coverage (GCC/Clang)" OFF)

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
    src/generation/ConstraintSolver.cpp
    src/generation/DistanceTransform.cpp
    src/generation/HydraulicErosion.cpp
    src/generation/LayeredTerrain.cpp
    src/generation/NoiseFields.cpp
    src/generation/PerlinNoise.cpp
    src/generation/TerrainFilters.cpp
    src/generation/TerrainGenerator.cpp
    src/life/Decorations.cpp
    src/life/FirstPerson.cpp
    src/output/HeightmapExport.cpp
    src/output/TerrainMesh.cpp
    src/sandbox/MaterialReactions.cpp
    src/sandbox/MaterialSimulation.cpp
    src/sandbox/MaterialWorld.cpp
    src/sandbox/Sculpt.cpp
    src/sandbox/Wind.cpp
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
        src/app/Icons.cpp
        src/app/Icons.h
        src/app/MainWindow.cpp
        src/app/MainWindow.h
        src/app/MainWindowUi.cpp
        src/app/PaintWidget.cpp
        src/app/PaintWidget.h
        src/app/Theme.cpp
        src/app/Theme.h
        src/app/UiConstants.h
        src/view/TerrainShaders.h
        src/view/TerrainView.cpp
        src/view/TerrainView.h
        src/view/TerrainViewSculpt.cpp
        src/view/TerrainViewWalk.cpp
    )
    target_include_directories(cpp-terrain-project PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(cpp-terrain-project PRIVATE terrain_core ${TERRAIN_QT_LIBS})
    if(QT_VERSION_MAJOR EQUAL 6)
        # GUI app on Windows: no console window next to it (Qt 6 supplies the WinMain entry point)
        set_target_properties(cpp-terrain-project PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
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
        tests/generation/ConstraintSolverTest.cpp
        tests/generation/DistanceTransformTest.cpp
        tests/generation/HydraulicErosionTest.cpp
        tests/generation/LayeredTerrainTest.cpp
        tests/generation/NoiseFieldsTest.cpp
        tests/generation/PerlinNoiseTest.cpp
        tests/generation/TerrainFiltersTest.cpp
        tests/generation/TerrainGeneratorTest.cpp
        tests/life/DecorationsTest.cpp
        tests/life/FirstPersonTest.cpp
        tests/output/HeightmapExportTest.cpp
        tests/output/TerrainMeshTest.cpp
        tests/sandbox/MaterialReactionsTest.cpp
        tests/sandbox/MaterialSimulationTest.cpp
        tests/sandbox/MaterialWindTest.cpp
        tests/sandbox/MaterialWorldTest.cpp
        tests/sandbox/SculptTest.cpp
        tests/sandbox/WindTest.cpp
        tests/integration/SketchToExportTest.cpp
    )
    target_link_libraries(terrain_tests PRIVATE terrain_core GTest::gtest_main)
    if(TERRAIN_COVERAGE)
        # gcov instrumentation; meant for GCC/Clang on Linux (CI and the Docker image).
        if(MINGW)
            # Its libgcov pulls in msvcrt next to UCRT and the test binary crashes at start
            message(FATAL_ERROR "TERRAIN_COVERAGE is not supported with MinGW: run scripts/coverage.sh on Linux or in Docker")
        endif()
        foreach(target terrain_core terrain_tests)
            target_compile_options(${target} PRIVATE --coverage -O0)
            target_link_options(${target} PRIVATE --coverage)
        endforeach()
    elseif(MINGW)
        # Bundle the runtime so tests never load a mismatched libstdc++/winpthread
        # DLL from PATH (e.g. the copies shipped with Git for Windows).
        target_link_options(terrain_tests PRIVATE -static)
    endif()
    include(GoogleTest)
    gtest_discover_tests(terrain_tests)
endif()
