/**
 * @file MainWindow.h
 * @brief Main application window: sketch canvas and live 3D terrain view side by side.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPointer>

class PaintWidget;
class TerrainView;
class QCheckBox;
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
    void onGenerateTerrain();          ///< Starts (or queues) a terrain generation
    void onBrushSizeChanged(int size); ///< Updates brush size and its label
    void onErosionChanged(int value);  ///< Updates the erosion label
    void onNewSeed();                  ///< Rolls a new seed and regenerates if live
    void onSketchChanged();            ///< Schedules a live regeneration

private:
    QWidget* buildToolbar();
    QWidget* buildBottomBar();
    void applyStyle();
    void updateSeedLabel();
    void finishGeneration();

    PaintWidget* paintWidget = nullptr;
    TerrainView* terrainView = nullptr;
    QPushButton* generateButton = nullptr;
    QCheckBox* livePreviewBox = nullptr;
    QSlider* brushSlider = nullptr;
    QLabel* brushLabel = nullptr;
    QSlider* erosionSlider = nullptr;
    QLabel* erosionLabel = nullptr;
    QLabel* seedLabel = nullptr;
    QLabel* statusLabel = nullptr;
    QProgressBar* progressBar = nullptr;
    QTimer* liveTimer = nullptr;

    QPointer<QThread> worker;           ///< Running generation, if any
    bool regenerateQueued = false;      ///< A request arrived during a running generation
    unsigned int seed = 12345;          ///< Noise seed for terrain variation

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;
};

#endif // MAINWINDOW_H
