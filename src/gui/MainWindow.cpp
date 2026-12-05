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
#include "../../include/terrain-generator/LayeredTerrain.h"
#include "../../include/terrain-generator/PaintWidget.h"
#include "../../include/terrain-generator/TerrainView.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSlider>
#include <QSplitter>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <memory>

namespace {

constexpr int kTerrainSize = 256;       ///< Heightmap resolution (cells per side)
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
    auto* brushGroup = new QButtonGroup(this);
    brushGroup->setExclusive(true);
    const std::pair<terrain::BrushType, const char*> brushes[] = {
        {terrain::BrushType::Ridge, "Ridge"},
        {terrain::BrushType::Valley, "Valley / River"},
        {terrain::BrushType::Plateau, "Plateau"},
        {terrain::BrushType::Water, "Water"},
        {terrain::BrushType::Eraser, "Eraser"},
    };
    for (const auto& [type, name] : brushes) {
        auto* button = new QPushButton(name);
        button->setObjectName("brushBtn");
        button->setCheckable(true);
        button->setChecked(type == terrain::BrushType::Ridge);
        button->setIcon(colorSwatch(PaintWidget::brushColor(type)));
        brushGroup->addButton(button, static_cast<int>(type));
        bar->addWidget(button);
    }
    connect(brushGroup, &QButtonGroup::idClicked, this, [this](int id) {
        paintWidget->setBrush(static_cast<terrain::BrushType>(id));
    });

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
    connect(clearButton, &QPushButton::clicked, paintWidget, &PaintWidget::clear);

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

void MainWindow::onBrushSizeChanged(int size) {
    paintWidget->setBrushSize(size);
    brushLabel->setText(QString::number(size) + "px");
}

void MainWindow::onErosionChanged(int value) {
    erosionLabel->setText(QString::number(value / static_cast<double>(kErosionSteps), 'f', 1) + "x");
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

    terrain::LayeredParams params;
    params.seed = seed;
    params.erosionDensity = erosionSlider->value() / static_cast<double>(kErosionSteps);
    const terrain::SketchLayers layers = paintWidget->layers(kTerrainSize);

    progressBar->setValue(0);
    progressBar->setVisible(true);
    statusLabel->setText("Generating...");

    auto result = std::make_shared<GenerationResult>();
    result->seaLevel = params.seaLevel;

    worker = QThread::create([this, layers, params, result]() {
        auto report = [this](double fraction) {
            QMetaObject::invokeMethod(this, [this, fraction]() {
                progressBar->setValue(static_cast<int>(fraction * 100));
            }, Qt::QueuedConnection);
        };
        try {
            result->heights = terrain::generateLayeredTerrain(layers, params, report);
        } catch (const std::exception& e) {
            result->error = QString::fromUtf8(e.what());
        }
    });

    connect(worker, &QThread::finished, this, [this, result]() {
        if (result->error.isEmpty()) {
            terrainView->setTerrain(result->heights, result->seaLevel);
            statusLabel->setText(QString("Seed %1 - drag to orbit, wheel to zoom").arg(seed));
        } else {
            statusLabel->setText("Generation failed");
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
    if (regenerateQueued) {
        regenerateQueued = false;
        onGenerateTerrain();
    }
}
