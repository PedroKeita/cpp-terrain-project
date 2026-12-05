/**
 * @file MainWindow.cpp
 * @brief Main window: semantic sketch canvas and embedded live 3D view.
 *
 * This class manages:
 * - Brush, size, erosion and seed controls
 * - Background terrain generation (terrain::generateLayeredTerrain)
 * - Debounced live preview after each stroke
 * - Sending the heightmap to the embedded TerrainView
 */

#include "../../include/terrain-generator/MainWindow.h"
#include "../../include/terrain-generator/Decorations.h"
#include "../../include/terrain-generator/HeightmapExport.h"
#include "../../include/terrain-generator/LayeredTerrain.h"
#include "../../include/terrain-generator/PaintWidget.h"
#include "../../include/terrain-generator/TerrainView.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QSlider>
#include <QSplitter>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <iterator>
#include <memory>
#include <stdexcept>

namespace {

constexpr int kTerrainSize = 384;       ///< Preview resolution: ~1 s per generation
constexpr int kSwatchSize = 12;         ///< Brush colour icon size in pixels
constexpr int kErosionSteps = 10;       ///< Slider steps per 1.0 erosion density
constexpr int kErosionMax = 30;         ///< Slider max (3.0 droplets per cell)
constexpr int kErosionDefault = 10;
constexpr int kDefaultBrushSize = 4;
constexpr int kMaxBrushSize = 40;
constexpr int kLiveDelayMs = 300;       ///< Debounce between stroke end and regeneration
constexpr int kDefaultSunAzimuth = 135;

QIcon colorSwatch(const QColor& color) {
    QPixmap pixmap(kSwatchSize, kSwatchSize);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(color);
    p.setPen(QColor("#e0e0e0"));
    p.drawEllipse(1, 1, kSwatchSize - 2, kSwatchSize - 2);
    return QIcon(pixmap);
}

/// Shared state between the worker thread and the UI thread for one generation.
struct GenerationResult {
    Eigen::MatrixXd heights;
    double seaLevel = 0.0;
    QString error;
};

/// 16-bit grayscale PNG through Qt (Unreal accepts it directly).
void writePng16(const QString& path, const Eigen::MatrixXd& heights) {
    const std::vector<std::uint16_t> samples = terrain::toUint16(heights);
    const int rows = static_cast<int>(heights.rows()), cols = static_cast<int>(heights.cols());
    QImage image(cols, rows, QImage::Format_Grayscale16);
    for (int y = 0; y < rows; ++y) {
        auto* line = reinterpret_cast<quint16*>(image.scanLine(y));
        for (int x = 0; x < cols; ++x) line[x] = samples[static_cast<std::size_t>(y) * cols + x];
    }
    if (!image.save(path, "PNG")) throw std::runtime_error("Could not write " + path.toStdString());
}

/// Picks the writer from the file extension. Runs on the worker thread.
void exportTerrain(const QString& path, const Eigen::MatrixXd& heights) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    const std::string file = QFile::encodeName(path).toStdString();
    if (suffix == "png") writePng16(path, heights);
    else if (suffix == "raw") terrain::writeRaw16(file, heights);
    else if (suffix == "pgm") terrain::writePgm16(file, heights);
    else if (suffix == "obj") terrain::writeObj(file, terrain::buildTerrainMesh(heights));
    else throw std::runtime_error("Unsupported export format: ." + suffix.toStdString());
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    applyStyle();

    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(14);

    auto* title = new QLabel("3D Terrain Generator");
    title->setObjectName("title");
    auto* subtitle = new QLabel("Ridges become mountain crests, valleys carve rivers, plateaus stay flat "
                                "and water becomes sea. The 3D view updates as you draw.");
    subtitle->setObjectName("subtitle");
    subtitle->setWordWrap(true);

    // Canvas (left) and 3D view (right)
    auto* canvasFrame = new QFrame();
    canvasFrame->setObjectName("canvas");
    auto* canvasLayout = new QVBoxLayout(canvasFrame);
    canvasLayout->setContentsMargins(0, 0, 0, 0);
    paintWidget = new PaintWidget();
    canvasLayout->addWidget(paintWidget);

    auto* viewFrame = new QFrame();
    viewFrame->setObjectName("viewFrame");
    auto* viewLayout = new QVBoxLayout(viewFrame);
    viewLayout->setContentsMargins(0, 0, 0, 0);
    terrainView = new TerrainView();
    terrainView->setSunAzimuth(kDefaultSunAzimuth);
    viewLayout->addWidget(terrainView);

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(canvasFrame);
    splitter->addWidget(viewFrame);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(buildToolbar());
    layout->addWidget(splitter, 1);
    layout->addWidget(buildBottomBar());
    setCentralWidget(page);

    liveTimer = new QTimer(this);
    liveTimer->setSingleShot(true);
    liveTimer->setInterval(kLiveDelayMs);
    connect(liveTimer, &QTimer::timeout, this, &MainWindow::onGenerateTerrain);
    connect(paintWidget, &PaintWidget::sketchChanged, this, &MainWindow::onSketchChanged);
    connect(paintWidget, &PaintWidget::decorChanged, this, &MainWindow::onDecorChanged);
    connect(paintWidget, &PaintWidget::brushSizeRequested, brushSlider, &QSlider::setValue);
    connect(paintWidget, &PaintWidget::historyChanged, this, [this](bool canUndo, bool canRedo) {
        undoButton->setEnabled(canUndo);
        redoButton->setEnabled(canRedo);
    });
    installShortcuts();

    resize(1400, 820);
}

MainWindow::~MainWindow() {
    // The worker captures this window; let it finish before members are destroyed.
    if (worker) worker->wait();
}

QWidget* MainWindow::buildToolbar() {
    auto* toolbar = new QFrame();
    toolbar->setObjectName("toolbar");
    auto* bar = new QHBoxLayout(toolbar);
    bar->setContentsMargins(15, 10, 15, 10);
    bar->setSpacing(10);

    // Semantic brushes
    brushGroup = new QButtonGroup(this);
    brushGroup->setExclusive(true);
    const std::pair<terrain::BrushType, const char*> brushes[] = {
        {terrain::BrushType::Ridge, "Ridge"},
        {terrain::BrushType::Valley, "Valley / River"},
        {terrain::BrushType::Plateau, "Plateau"},
        {terrain::BrushType::Water, "Water"},
        {terrain::BrushType::Eraser, "Eraser"},
        {terrain::BrushType::Flowers, "Flowers"},
        {terrain::BrushType::Sheep, "Sheep"},
        {terrain::BrushType::Deer, "Deer"},
    };
    int shortcut = 1;
    for (const auto& [type, name] : brushes) {
        auto* button = new QPushButton(name);
        button->setObjectName("brushBtn");
        button->setCheckable(true);
        button->setChecked(type == terrain::BrushType::Ridge);
        button->setIcon(colorSwatch(PaintWidget::brushColor(type)));
        button->setToolTip(QString("Shortcut: %1").arg(shortcut++));
        brushGroup->addButton(button, static_cast<int>(type));
        bar->addWidget(button);
    }
    connect(brushGroup, &QButtonGroup::idClicked, this, &MainWindow::selectBrush);

    undoButton = new QPushButton("Undo");
    undoButton->setToolTip("Undo last stroke (Ctrl+Z)");
    undoButton->setEnabled(false);
    connect(undoButton, &QPushButton::clicked, paintWidget, &PaintWidget::undo);
    redoButton = new QPushButton("Redo");
    redoButton->setToolTip("Redo (Ctrl+Y or Ctrl+Shift+Z)");
    redoButton->setEnabled(false);
    connect(redoButton, &QPushButton::clicked, paintWidget, &PaintWidget::redo);

    // Brush size
    brushSlider = new QSlider(Qt::Horizontal);
    brushSlider->setRange(1, kMaxBrushSize);
    brushSlider->setValue(kDefaultBrushSize);
    brushSlider->setFixedWidth(110);
    brushLabel = new QLabel();
    brushLabel->setFixedWidth(40);
    connect(brushSlider, &QSlider::valueChanged, this, &MainWindow::onBrushSizeChanged);
    onBrushSizeChanged(kDefaultBrushSize);

    // Erosion ("terrain age"): hydraulic erosion droplets per cell
    erosionSlider = new QSlider(Qt::Horizontal);
    erosionSlider->setRange(0, kErosionMax);
    erosionSlider->setValue(kErosionDefault);
    erosionSlider->setFixedWidth(110);
    erosionSlider->setToolTip("Terrain age: more rain droplets carve deeper gullies (0 = off)");
    erosionLabel = new QLabel();
    erosionLabel->setFixedWidth(40);
    connect(erosionSlider, &QSlider::valueChanged, this, &MainWindow::onErosionChanged);
    connect(erosionSlider, &QSlider::sliderReleased, this, &MainWindow::onSketchChanged);
    onErosionChanged(kErosionDefault);

    // Seed: same sketch + same seed = same terrain
    seedLabel = new QLabel();
    auto* newSeedButton = new QPushButton("New Seed");
    newSeedButton->setToolTip("Generate a different variation of the same sketch");
    connect(newSeedButton, &QPushButton::clicked, this, &MainWindow::onNewSeed);
    updateSeedLabel();

    auto* clearButton = new QPushButton("Clear");
    clearButton->setObjectName("clearBtn");
    clearButton->setToolTip("Erase the whole sketch (can be undone)");
    connect(clearButton, &QPushButton::clicked, paintWidget, &PaintWidget::clear);

    bar->addSpacing(6);
    bar->addWidget(undoButton);
    bar->addWidget(redoButton);
    bar->addSpacing(6);
    bar->addWidget(new QLabel("Size:"));
    bar->addWidget(brushSlider);
    bar->addWidget(brushLabel);
    bar->addWidget(new QLabel("Erosion:"));
    bar->addWidget(erosionSlider);
    bar->addWidget(erosionLabel);
    bar->addStretch();
    bar->addWidget(seedLabel);
    bar->addWidget(newSeedButton);
    bar->addWidget(clearButton);
    return toolbar;
}

QWidget* MainWindow::buildBottomBar() {
    auto* panel = new QWidget();
    auto* bar = new QHBoxLayout(panel);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(14);

    livePreviewBox = new QCheckBox("Live preview");
    livePreviewBox->setChecked(true);
    livePreviewBox->setToolTip("Regenerate the 3D terrain automatically after each stroke");

    generateButton = new QPushButton("Generate 3D Terrain");
    generateButton->setObjectName("generateBtn");
    generateButton->setCursor(Qt::PointingHandCursor);
    connect(generateButton, &QPushButton::clicked, this, &MainWindow::onGenerateTerrain);

    exportButton = new QPushButton("Export...");
    exportButton->setToolTip("Export a heightmap (PNG/RAW/PGM 16-bit) or mesh (OBJ) at a chosen resolution");
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::onExport);

    walkButton = new QPushButton("Walk (F)");
    walkButton->setCheckable(true);
    walkButton->setToolTip("Explore the terrain in first person: WASD, mouse, Space, E picks flowers, Esc exits");
    connect(walkButton, &QPushButton::clicked, terrainView, &TerrainView::setWalkMode);
    connect(terrainView, &TerrainView::walkModeChanged, this, [this](bool walking) {
        walkButton->setChecked(walking);
        if (walking) statusLabel->setText("Walking - Esc or F to return to the orbit view");
        else if (!terrainView->hasTerrain()) statusLabel->setText("Generate a terrain first, then walk on it");
    });

    progressBar = new QProgressBar();
    progressBar->setRange(0, 100);
    progressBar->setTextVisible(false);
    progressBar->setFixedWidth(160);
    progressBar->setVisible(false);
    statusLabel = new QLabel("Draw something to start");

    auto* sunSlider = new QSlider(Qt::Horizontal);
    sunSlider->setRange(0, 359);
    sunSlider->setValue(kDefaultSunAzimuth);
    sunSlider->setFixedWidth(160);
    sunSlider->setToolTip("Sun direction");
    connect(sunSlider, &QSlider::valueChanged, terrainView, &TerrainView::setSunAzimuth);

    bar->addWidget(livePreviewBox);
    bar->addWidget(generateButton);
    bar->addWidget(exportButton);
    bar->addWidget(walkButton);
    bar->addWidget(progressBar);
    bar->addWidget(statusLabel);
    bar->addStretch();
    bar->addWidget(new QLabel("Sun:"));
    bar->addWidget(sunSlider);
    return panel;
}

void MainWindow::applyStyle() {
    const QString style = R"(
        * {
            font-family: 'Segoe UI', Arial, sans-serif;
        }
        QMainWindow, QWidget {
            background-color: #121212;
            color: #e0e0e0;
        }
        QPushButton {
            background-color: #2d2d2d;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 12px 24px;
            font-size: 14px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
        }
        QPushButton:pressed {
            background-color: #1d1d1d;
        }
        QPushButton#generateBtn {
            background-color: #1a73e8;
            font-size: 16px;
            padding: 16px 32px;
        }
        QPushButton#generateBtn:hover {
            background-color: #2b7de9;
        }
        QPushButton#clearBtn {
            background-color: #c62828;
        }
        QPushButton#clearBtn:hover {
            background-color: #d32f2f;
        }
        QPushButton#brushBtn {
            padding: 8px 14px;
            font-size: 13px;
            border: 2px solid transparent;
        }
        QPushButton#brushBtn:checked {
            border: 2px solid #1a73e8;
            background-color: #263850;
        }
        QFrame#viewFrame {
            background-color: #000000;
            border-radius: 8px;
        }
        QProgressBar {
            background: #2d2d2d;
            border: none;
            border-radius: 4px;
            height: 8px;
            text-align: center;
        }
        QProgressBar::chunk {
            background: #1a73e8;
            border-radius: 4px;
        }
        QCheckBox {
            color: #e0e0e0;
            font-size: 13px;
        }
        QLabel {
            color: #b0b0b0;
            font-size: 13px;
        }
        QLabel#title {
            color: #ffffff;
            font-size: 24px;
            font-weight: bold;
        }
        QLabel#subtitle {
            color: #888888;
            font-size: 14px;
        }
        QSlider::groove:horizontal {
            border: none;
            height: 6px;
            background: #3d3d3d;
            border-radius: 3px;
        }
        QSlider::handle:horizontal {
            background: #1a73e8;
            width: 18px;
            height: 18px;
            margin: -6px 0;
            border-radius: 9px;
        }
        QSlider::handle:horizontal:hover {
            background: #2b7de9;
        }
        QFrame#toolbar {
            background-color: #1e1e1e;
            border-radius: 12px;
            padding: 10px;
        }
        QFrame#canvas {
            background-color: #ffffff;
            border-radius: 8px;
        }
    )";
    setStyleSheet(style);
}

void MainWindow::selectBrush(int id) {
    if (QAbstractButton* button = brushGroup->button(id)) button->setChecked(true);
    paintWidget->setBrush(static_cast<terrain::BrushType>(id));
}

void MainWindow::installShortcuts() {
    auto bind = [this](const QKeySequence& keys, auto slot) {
        connect(new QShortcut(keys, this), &QShortcut::activated, this, slot);
    };
    bind(QKeySequence::Undo, [this] { paintWidget->undo(); });
    bind(QKeySequence::Redo, [this] { paintWidget->redo(); });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), [this] { paintWidget->redo(); });
    bind(QKeySequence(Qt::Key_BracketLeft), [this] { brushSlider->setValue(brushSlider->value() - 2); });
    bind(QKeySequence(Qt::Key_BracketRight), [this] { brushSlider->setValue(brushSlider->value() + 2); });
    bind(QKeySequence(Qt::Key_G), [this] { onGenerateTerrain(); });
    bind(QKeySequence(Qt::Key_N), [this] { onNewSeed(); });
    bind(QKeySequence(Qt::Key_F), [this] { terrainView->setWalkMode(!terrainView->isWalking()); });

    const terrain::BrushType order[] = {terrain::BrushType::Ridge, terrain::BrushType::Valley,
                                        terrain::BrushType::Plateau, terrain::BrushType::Water,
                                        terrain::BrushType::Eraser, terrain::BrushType::Flowers,
                                        terrain::BrushType::Sheep, terrain::BrushType::Deer};
    for (int i = 0; i < static_cast<int>(std::size(order)); ++i) {
        const int id = static_cast<int>(order[i]);
        bind(QKeySequence(Qt::Key_1 + i), [this, id] { selectBrush(id); });
    }
}

void MainWindow::onBrushSizeChanged(int size) {
    paintWidget->setBrushSize(size);
    brushLabel->setText(QString::number(size) + "px");
}

void MainWindow::onErosionChanged(int value) {
    erosionLabel->setText(QString::number(value / static_cast<double>(kErosionSteps), 'f', 1) + "x");
}

void MainWindow::onDecorChanged() {
    if (lastHeights.size() == 0) return;  // shown once the first terrain is generated
    const terrain::DecorRequest request = paintWidget->decorations(static_cast<int>(lastHeights.rows()));
    terrainView->setDecorations(terrain::placeDecorations(lastHeights, lastSeaLevel, request, seed));
}

void MainWindow::onNewSeed() {
    seed = QRandomGenerator::global()->bounded(1u, 1000000u);
    updateSeedLabel();
    onSketchChanged();
}

void MainWindow::updateSeedLabel() {
    seedLabel->setText(QString("Seed: %1").arg(seed));
}

void MainWindow::onSketchChanged() {
    if (livePreviewBox->isChecked()) liveTimer->start();  // restarts the debounce window
}

void MainWindow::onGenerateTerrain() {
    if (worker) {  // coalesce: run once more after the current generation
        regenerateQueued = true;
        return;
    }
    if (paintWidget->isEmpty()) {
        statusLabel->setText("Draw at least one stroke (e.g. a ridge)");
        return;
    }
    const unsigned int usedSeed = seed;
    runGeneration(kTerrainSize, {}, [this, usedSeed](const Eigen::MatrixXd& heights, double seaLevel) {
        terrainView->setTerrain(heights, seaLevel);
        lastHeights = heights;
        lastSeaLevel = seaLevel;
        onDecorChanged();
        statusLabel->setText(QString("Seed %1 - drag to orbit, wheel to zoom").arg(usedSeed));
    });
}

void MainWindow::onExport() {
    if (worker) {
        statusLabel->setText("Wait for the current generation to finish, then export");
        return;
    }
    if (paintWidget->isEmpty()) {
        QMessageBox::information(this, "Nothing to export", "Draw a terrain before exporting.");
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, "Export terrain", "terrain.png",
        "16-bit PNG heightmap (*.png);;Unity RAW 16-bit (*.raw);;16-bit PGM heightmap (*.pgm);;OBJ mesh (*.obj)");
    if (path.isEmpty()) return;

    const QStringList sizes = {"257", "513", "1025"};
    bool ok = false;
    const QString choice = QInputDialog::getItem(
        this, "Export resolution",
        "Heightmap size in cells (Unity prefers 2^n + 1; larger takes longer):", sizes, 1, false, &ok);
    if (!ok) return;

    auto writer = [path](const Eigen::MatrixXd& heights) { exportTerrain(path, heights); };
    runGeneration(choice.toInt(), writer, [this, path](const Eigen::MatrixXd&, double) {
        statusLabel->setText("Exported " + QFileInfo(path).fileName());
    });
}

void MainWindow::runGeneration(int size, const WorkerStep& inWorker, const DoneCallback& onDone) {
    terrain::LayeredParams params;
    params.seed = seed;
    params.erosionDensity = erosionSlider->value() / static_cast<double>(kErosionSteps);
    const terrain::SketchLayers layers = paintWidget->layers(size);

    progressBar->setValue(0);
    progressBar->setVisible(true);
    generateButton->setEnabled(false);
    exportButton->setEnabled(false);
    statusLabel->setText(QString("Generating %1x%1...").arg(size));

    auto result = std::make_shared<GenerationResult>();
    result->seaLevel = params.seaLevel;

    worker = QThread::create([this, layers, params, result, inWorker]() {
        auto report = [this](double fraction) {
            QMetaObject::invokeMethod(this, [this, fraction]() {
                progressBar->setValue(static_cast<int>(fraction * 100));
            }, Qt::QueuedConnection);
        };
        try {
            result->heights = terrain::generateLayeredTerrain(layers, params, report);
            if (inWorker) inWorker(result->heights);
        } catch (const std::exception& e) {
            result->error = QString::fromUtf8(e.what());
        }
    });

    connect(worker, &QThread::finished, this, [this, result, onDone]() {
        if (result->error.isEmpty()) {
            onDone(result->heights, result->seaLevel);
        } else {
            statusLabel->setText("Failed");
            QMessageBox::warning(this, "Terrain generation failed", result->error);
        }
        finishGeneration();
    });
    worker->start();
}

void MainWindow::finishGeneration() {
    worker->deleteLater();
    worker = nullptr;
    progressBar->setVisible(false);
    generateButton->setEnabled(true);
    exportButton->setEnabled(true);
    if (regenerateQueued) {
        regenerateQueued = false;
        onGenerateTerrain();
    }
}
