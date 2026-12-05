/**
 * @file MainWindow.cpp
 * @brief Implementation of the main window for 3D terrain generation application.
 *
 * This class manages:
 * - User graphical interface
 * - Drawing page
 * - 3D visualization page
 * - Semantic brush selection and noise seed
 * - Conversion of sketch layers to heightmap (terrain::generateLayeredTerrain)
 * - Sending heightmap to 3D renderer
 */

#include "../../include/terrain-generator/MainWindow.h"
#include "../../include/terrain-generator/PaintWidget.h"
#include "../../include/terrain-generator/ShowTerrain.h"
#include <QHBoxLayout>
#include <QPushButton>
#include <QStackedWidget>
#include <QLabel>
#include <QSlider>
#include <QFrame>
#include <QApplication>
#include <QButtonGroup>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QProgressDialog>
#include <QThread>
#include <memory>
#include <QRandomGenerator>
#include "../../include/terrain-generator/LayeredTerrain.h"

namespace {
constexpr int kTerrainSize = 256; ///< Heightmap resolution (pixels per side)
constexpr int kSwatchSize = 12;   ///< Brush colour icon size in pixels
constexpr int kErosionSteps = 10; ///< Slider steps per 1.0 erosion density
constexpr int kErosionMax = 30;   ///< Slider max (3.0 droplets per cell)
constexpr int kErosionDefault = 10;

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
}

/**
 * @brief Constructs the main window and initializes the entire graphical interface.
 * @param parent Parent widget of the main window.
 */
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    // Global dark and modern style
    QString style = R"(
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
        QPushButton#backBtn {
            background-color: #424242;
        }
        QPushButton#backBtn:hover {
            background-color: #616161;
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

    stack = new QStackedWidget(this);

    // ========== PAGE 1 - DRAWING ==========
    page1 = new QWidget();
    QVBoxLayout* mainLayout = new QVBoxLayout(page1);
    mainLayout->setContentsMargins(30, 30, 30, 30);
    mainLayout->setSpacing(20);

    // Header
    QLabel* titleLabel = new QLabel("3D Terrain Generator");
    titleLabel->setObjectName("title");

    QLabel* subtitleLabel = new QLabel("Pick a brush: ridges become mountain crests, valleys carve rivers, "
                                       "plateaus stay flat and water becomes sea");
    subtitleLabel->setObjectName("subtitle");

    // Toolbar
    QFrame* toolbar = new QFrame();
    toolbar->setObjectName("toolbar");
    QHBoxLayout* toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(15, 10, 15, 10);
    toolbarLayout->setSpacing(10);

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
        const QColor color = PaintWidget::brushColor(type);
        button->setIcon(colorSwatch(color));
        brushGroup->addButton(button, static_cast<int>(type));
        toolbarLayout->addWidget(button);
    }
    connect(brushGroup, &QButtonGroup::idClicked, this, [this](int id) {
        paintWidget->setBrush(static_cast<terrain::BrushType>(id));
    });

    // Brush size
    QLabel* brushIcon = new QLabel("Size:");
    brushSlider = new QSlider(Qt::Horizontal);
    brushSlider->setRange(1, 40);
    brushSlider->setValue(4);
    brushSlider->setFixedWidth(150);

    brushLabel = new QLabel("4px");
    brushLabel->setFixedWidth(40);

    // Erosion ("terrain age"): hydraulic erosion droplets per cell
    QLabel* erosionIcon = new QLabel("Erosion:");
    erosionSlider = new QSlider(Qt::Horizontal);
    erosionSlider->setRange(0, kErosionMax);
    erosionSlider->setValue(kErosionDefault);
    erosionSlider->setFixedWidth(110);
    erosionSlider->setToolTip("Terrain age: more rain droplets carve deeper gullies (0 = off)");
    erosionLabel = new QLabel();
    erosionLabel->setFixedWidth(40);
    connect(erosionSlider, &QSlider::valueChanged, this, &MainWindow::onErosionChanged);
    onErosionChanged(kErosionDefault);

    // Seed: same sketch + same seed = same terrain
    seedLabel = new QLabel();
    newSeedButton = new QPushButton("New Seed");
    newSeedButton->setToolTip("Generate a different variation of the same sketch");
    connect(newSeedButton, &QPushButton::clicked, this, &MainWindow::onNewSeed);
    updateSeedLabel();

    // Clear button
    clearButton = new QPushButton("Clear");
    clearButton->setObjectName("clearBtn");
    clearButton->setFixedWidth(100);

    toolbarLayout->addWidget(brushIcon);
    toolbarLayout->addWidget(brushSlider);
    toolbarLayout->addWidget(brushLabel);
    toolbarLayout->addWidget(erosionIcon);
    toolbarLayout->addWidget(erosionSlider);
    toolbarLayout->addWidget(erosionLabel);
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(seedLabel);
    toolbarLayout->addWidget(newSeedButton);
    toolbarLayout->addWidget(clearButton);

    // Drawing canvas
    QFrame* canvasFrame = new QFrame();
    canvasFrame->setObjectName("canvas");
    QVBoxLayout* canvasLayout = new QVBoxLayout(canvasFrame);
    canvasLayout->setContentsMargins(0, 0, 0, 0);

    paintWidget = new PaintWidget(this);
    paintWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    canvasLayout->addWidget(paintWidget);

    // Generate button
    generateButton = new QPushButton("Generate 3D Terrain");
    generateButton->setObjectName("generateBtn");
    generateButton->setCursor(Qt::PointingHandCursor);

    // Layout
    mainLayout->addWidget(titleLabel);
    mainLayout->addWidget(subtitleLabel);
    mainLayout->addWidget(toolbar);
    mainLayout->addWidget(canvasFrame, 1);
    mainLayout->addWidget(generateButton, 0, Qt::AlignCenter);

    // ========== PAGE 2 - VISUALIZER ==========
    page2 = new QWidget();
    QVBoxLayout* layout2 = new QVBoxLayout(page2);
    layout2->setContentsMargins(30, 30, 30, 30);
    layout2->setSpacing(20);

    // Page 2 header
    backButton = new QPushButton("<-  Back to Drawing");
    backButton->setObjectName("backBtn");
    backButton->setCursor(Qt::PointingHandCursor);
    backButton->setFixedWidth(200);

    QLabel* viewerTitle = new QLabel("3D Visualizer");
    viewerTitle->setObjectName("title");

    QLabel* viewerInfo = new QLabel("The terrain has been generated in a separate window.\n\nControls:\n- Drag mouse: Rotate\n- Scroll: Zoom\n- Shift + Drag: Move\n- L: Wireframe\n- O: Orthographic/Perspective\n- ESC: Close");
    viewerInfo->setStyleSheet("color: #888888; font-size: 14px; line-height: 1.6;");
    viewerInfo->setAlignment(Qt::AlignCenter);

    layout2->addWidget(backButton, 0, Qt::AlignLeft);
    layout2->addStretch();
    layout2->addWidget(viewerTitle, 0, Qt::AlignCenter);
    layout2->addWidget(viewerInfo, 0, Qt::AlignCenter);
    layout2->addStretch();

    // Stack
    stack->addWidget(page1);
    stack->addWidget(page2);
    setCentralWidget(stack);

    // Connections
    connect(generateButton, &QPushButton::clicked, this, &MainWindow::onGenerateTerrain);
    connect(backButton, &QPushButton::clicked, this, &MainWindow::onBackToDrawing);
    connect(clearButton, &QPushButton::clicked, [this]() {
        paintWidget->clear();
    });
    connect(brushSlider, &QSlider::valueChanged, this, &MainWindow::onBrushSizeChanged);

    // Initial size
    resize(1000, 750);
}

/**
 * @brief Updates brush size when slider is moved.
 * @param size Brush size in pixels.
 *
 * Slot connected to QSlider::valueChanged signal.
 */
void MainWindow::onBrushSizeChanged(int size)
{
    paintWidget->setBrushSize(size);
    brushLabel->setText(QString::number(size) + "px");
}

/**
 * @brief Processes drawing and generates 3D terrain.
 *
 * Steps executed:
 * - Captures user drawing
 * - Resizes image
 * - Extracts gradient with Sobel
 * - Calculates distance to drawn points
 * - Forms mountain base
 * - Applies multi-scale Perlin noise
 * - Smooths and applies light erosion
 * - Sends heightmap to 3D renderer
 *
 * Slot connected to "Generate 3D Terrain" button.
 */
void MainWindow::onGenerateTerrain()
{
    if (paintWidget->isEmpty()) {
        QMessageBox::information(this, "Nothing to generate",
                                 "Draw at least one stroke (e.g. a ridge) before generating.");
        return;
    }

    terrain::LayeredParams params;
    params.seed = seed;
    params.erosionDensity = erosionSlider->value() / static_cast<double>(kErosionSteps);
    const terrain::SketchLayers layers = paintWidget->layers(kTerrainSize);

    auto* progress = new QProgressDialog("Generating terrain (solving + eroding)...", QString(), 0, 100, this);
    progress->setCancelButton(nullptr);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setValue(0);
    generateButton->setEnabled(false);

    // Generation is pure, so it can run off the UI thread; results come back via shared state.
    auto result = std::make_shared<Eigen::MatrixXd>();
    auto error = std::make_shared<QString>();
    const QPointer<QProgressDialog> dialog(progress);

    QThread* worker = QThread::create([this, layers, params, result, error, dialog]() {
        auto report = [this, dialog](double fraction) {
            QMetaObject::invokeMethod(this, [dialog, fraction]() {
                if (dialog) dialog->setValue(static_cast<int>(fraction * 100));
            }, Qt::QueuedConnection);
        };
        try {
            *result = terrain::generateLayeredTerrain(layers, params, report);
        } catch (const std::exception& e) {
            *error = QString::fromUtf8(e.what());
        }
    });

    connect(worker, &QThread::finished, this, [this, worker, progress, result, error, params]() {
        worker->deleteLater();
        progress->close();
        progress->deleteLater();
        generateButton->setEnabled(true);
        if (!error->isEmpty()) {
            QMessageBox::warning(this, "Terrain generation failed", *error);
            return;
        }
        stack->setCurrentIndex(1);
        showTerrain(*result, params.seaLevel);
    });
    worker->start();
}

/**
 * @brief Updates the erosion label when the slider moves.
 * @param value Slider value (kErosionSteps = 1.0 droplet per cell).
 */
void MainWindow::onErosionChanged(int value)
{
    erosionLabel->setText(QString::number(value / static_cast<double>(kErosionSteps), 'f', 1) + "x");
}

/**
 * @brief Picks a new random seed so the same sketch yields a new variation.
 */
void MainWindow::onNewSeed()
{
    seed = QRandomGenerator::global()->bounded(1u, 1000000u);
    updateSeedLabel();
}

void MainWindow::updateSeedLabel()
{
    seedLabel->setText(QString("Seed: %1").arg(seed));
}

/**
 * @brief Returns from 3D visualization page to drawing page.
 *
 * Slot connected to back button.
 */
void MainWindow::onBackToDrawing()
{
    stack->setCurrentIndex(0);
}
