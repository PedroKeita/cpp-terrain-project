/**
 * @file MainWindow.h
 * @brief Main application window: sketch canvas and live 3D terrain view side by side.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "terrain-generator/sandbox/MaterialSimulation.h"
#include "terrain-generator/sandbox/Sculpt.h"

#include <Eigen/Core>
#include <QMainWindow>
#include <QPointer>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class PaintWidget;
class TerrainView;
class QAbstractButton;
class QButtonGroup;
class QHBoxLayout;
class QToolButton;
class QCheckBox;
class QDial;
class QLabel;
class QProgressBar;
class QPushButton;
class QSlider;
class QThread;
class QTimer;

/**
 * @class MainWindow
 * @brief Orchestrates sketching, background terrain generation and 3D display.
 *
 * Generation runs on a worker thread. With live preview enabled, every finished
 * stroke schedules a regeneration (debounced); requests arriving while a
 * generation is running are coalesced into a single follow-up run.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

public slots:
    void onGenerateTerrain();                        ///< Starts (or queues) a terrain generation
    void onBrushSizeChanged(int size);               ///< Updates brush size and its label
    void onErosionChanged(int value);                ///< Updates the erosion label
    void onNewSeed();                                ///< Rolls a new seed and regenerates if live
    void onSketchChanged();                          ///< Schedules a live regeneration
    void onExport();                                 ///< Generates at a chosen size and writes a file
    void onDecorChanged();                           ///< Re-places flowers and animals on the current terrain
    void onSculptDab(const terrain::SculptDab& dab); ///< Applies one dab to the shown terrain
    void onWindChanged();
    void onMaterialDab(terrain::Material material, double row, double col, double radius, bool remove);
    void undo(); ///< Undoes a sculpt stroke in sculpt mode, else a sketch stroke
    void redo();

private:
    /// Extra work run on the worker thread after generation (may throw).
    using WorkerStep = std::function<void(const Eigen::MatrixXd&)>;
    /// Called on the UI thread when generation succeeded.
    using DoneCallback = std::function<void(const Eigen::MatrixXd& heights, double seaLevel)>;

    void runGeneration(int size, const WorkerStep& inWorker, const DoneCallback& onDone);
    void installShortcuts();  ///< Keyboard shortcuts for drawing
    void selectBrush(int id); ///< Checks the rail button and sets the brush
    void updateSeedLabel();
    void finishGeneration();
    void showTerrain(); ///< Base terrain + sculpt layer -> 3D view
    void beginSculptStroke();
    void updateHistoryButtons();
    void selectSculptTool(terrain::SculptTool tool);
    void selectMaterial(terrain::Material material);
    bool ensureSimulation();    ///< Starts the material world on the current terrain
    void stopSimulation();      ///< Drops all materials, back to the plain terrain
    void showSimulationFrame(); ///< Pulls the newest simulated frame into the view
    QWidget* buildSculptTools();

    // Layout (MainWindowUi.cpp)
    void buildUi();
    QWidget* buildTopBar();
    QWidget* buildToolRail();
    QWidget* buildSketchCard();
    QWidget* buildViewCard();
    QWidget* buildStatusBar();
    QWidget* cardWithHeader(const QString& title, QWidget* content, QHBoxLayout*& headerRow);
    QToolButton* toolButton(const QString& iconName, const QString& tip);
    void applyTheme(bool dark); ///< Restyles everything and remembers the choice

    struct BrushIcon {
        QAbstractButton* button;
        QString icon;
        int type;
    };

    PaintWidget* paintWidget = nullptr;
    TerrainView* terrainView = nullptr;
    QPushButton* generateButton = nullptr;
    QPushButton* exportButton = nullptr;
    QToolButton* walkButton = nullptr;
    QToolButton* sculptButton = nullptr;
    QWidget* sculptTools = nullptr; ///< Raise/Lower/Smooth/Flatten, shown in sculpt mode
    QButtonGroup* sculptGroup = nullptr;
    QToolButton* playButton = nullptr;
    QDial* windDial = nullptr;
    QSlider* windSlider = nullptr;
    Eigen::Vector2f wind = Eigen::Vector2f::Zero(); ///< Cells per second, grid axes
    bool materialBrushActive = false;
    QToolButton* undoButton = nullptr;
    QToolButton* redoButton = nullptr;
    QToolButton* themeButton = nullptr;
    QToolButton* lifeToggle = nullptr;
    QWidget* lifeBox = nullptr;
    QButtonGroup* brushGroup = nullptr;
    QCheckBox* livePreviewBox = nullptr;
    QSlider* brushSlider = nullptr;
    QLabel* brushLabel = nullptr;
    QLabel* brushSizeIcon = nullptr;
    QSlider* erosionSlider = nullptr;
    QLabel* erosionLabel = nullptr;
    QSlider* sunSlider = nullptr;
    QLabel* sunIcon = nullptr;
    QLabel* logoLabel = nullptr;
    QLabel* seedLabel = nullptr;
    QLabel* statusLabel = nullptr;
    QProgressBar* progressBar = nullptr;
    QTimer* liveTimer = nullptr;

    bool darkMode = true;
    std::vector<std::pair<QAbstractButton*, QString>> themedIcons; ///< Recoloured on theme change
    std::vector<BrushIcon> brushIcons;

    QPointer<QThread> worker;                            ///< Running generation, if any
    bool regenerateQueued = false;                       ///< A request arrived during a running generation
    unsigned int seed = 12345;                           ///< Noise seed for terrain variation
    Eigen::MatrixXd baseHeights;                         ///< Last generated terrain, before sculpting
    Eigen::MatrixXd sculptOffset;                        ///< Sculpt layer added on top (empty = none)
    std::vector<Eigen::MatrixXd> sculptUndo, sculptRedo; ///< Offsets before/after each stroke
    Eigen::MatrixXd lastHeights;                         ///< Terrain currently shown (empty before the first run)
    double lastSeaLevel = 0.0;
    std::unique_ptr<terrain::MaterialSimulation> simulation; ///< Null until material is poured
    QTimer* simulationTimer = nullptr;                       ///< Pulls simulated frames into the view
    std::uint64_t shownFrame = 0;
    int shownExplosions = 0;
    std::string shownError; ///< Last simulation error already reported

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
};

#endif // MAINWINDOW_H
