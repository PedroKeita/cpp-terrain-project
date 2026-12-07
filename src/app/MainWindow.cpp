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

#include "app/MainWindow.h"
#include "app/PaintWidget.h"
#include "app/UiConstants.h"
#include "terrain-generator/generation/LayeredTerrain.h"
#include "terrain-generator/life/Decorations.h"
#include "terrain-generator/output/HeightmapExport.h"
#include "terrain-generator/sandbox/Wind.h"
#include "view/TerrainView.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDial>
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
#include <QSettings>
#include <QShortcut>
#include <QSlider>
#include <QSplitter>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>

namespace {

constexpr std::size_t kSculptHistory = 30;      ///< Sculpt strokes kept for undo
constexpr double kSculptRadiusPerBrushPx = 1.5; ///< Sculpt radius (cells) per sketch brush px
constexpr float kPourPerDab = 0.6f;             ///< Material height poured per dab at the brush centre
constexpr float kRemovePerDab = 1.5f;
constexpr float kCoverPerDab = 1.0f; ///< Plants and fire are 0..1 covers, not heights
constexpr int kFrameIntervalMs = 33; ///< How often the view pulls simulated frames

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
    const std::string file = QFile::encodeName(path).toStdString();
    const std::optional<terrain::ExportFormat> format = terrain::exportFormatFromPath(path.toStdString());
    if (!format) throw std::runtime_error("Unsupported export format: ." + QFileInfo(path).suffix().toStdString());
    switch (*format) { // no default: the compiler flags a format that is not handled
    case terrain::ExportFormat::Png16: writePng16(path, heights); return;
    case terrain::ExportFormat::Raw16: terrain::writeRaw16(file, heights); return;
    case terrain::ExportFormat::Pgm16: terrain::writePgm16(file, heights); return;
    case terrain::ExportFormat::Obj:   terrain::writeObj(file, terrain::buildTerrainMesh(heights)); return;
    }
    throw std::logic_error("Export format not handled"); // unreachable unless the enum is corrupted
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    paintWidget = new PaintWidget();
    terrainView = new TerrainView();
    terrainView->setSunAzimuth(ui::kDefaultSunAzimuth);
    buildUi();
    updateSeedLabel();
    applyTheme(QSettings().value("ui/darkTheme", true).toBool());

    liveTimer = new QTimer(this);
    liveTimer->setSingleShot(true);
    liveTimer->setInterval(ui::kLiveDelayMs);
    connect(liveTimer, &QTimer::timeout, this, &MainWindow::onGenerateTerrain);
    connect(paintWidget, &PaintWidget::sketchChanged, this, &MainWindow::onSketchChanged);
    connect(paintWidget, &PaintWidget::decorChanged, this, &MainWindow::onDecorChanged);
    connect(paintWidget, &PaintWidget::brushSizeRequested, brushSlider, &QSlider::setValue);
    connect(paintWidget, &PaintWidget::historyChanged, this, &MainWindow::updateHistoryButtons);
    connect(terrainView, &TerrainView::sculptStrokeStarted, this, &MainWindow::beginSculptStroke);
    connect(terrainView, &TerrainView::sculptDab, this, &MainWindow::onSculptDab);
    connect(terrainView, &TerrainView::sculptStrokeFinished, this, [this] {
        if (!materialBrushActive) onDecorChanged();
    });
    connect(terrainView, &TerrainView::materialDab, this, &MainWindow::onMaterialDab);
    simulationTimer = new QTimer(this);
    simulationTimer->setInterval(kFrameIntervalMs);
    connect(simulationTimer, &QTimer::timeout, this, &MainWindow::showSimulationFrame);
    installShortcuts();

    setWindowTitle("Terrain Sketch");
    resize(1440, 860);
}

MainWindow::~MainWindow() {
    // The worker captures this window; let it finish before members are destroyed.
    if (worker) worker->wait();
}

void MainWindow::selectBrush(int id) {
    const auto type = static_cast<terrain::BrushType>(id);
    const bool life =
        type == terrain::BrushType::Flowers || type == terrain::BrushType::Sheep || type == terrain::BrushType::Deer;
    if (life) lifeToggle->setChecked(true); // reveal the Life group when picked by shortcut
    if (QAbstractButton* button = brushGroup->button(id)) button->setChecked(true);
    paintWidget->setBrush(static_cast<terrain::BrushType>(id));
}

void MainWindow::installShortcuts() {
    auto bind = [this](const QKeySequence& keys, auto slot) {
        connect(new QShortcut(keys, this), &QShortcut::activated, this, slot);
    };
    bind(QKeySequence::Undo, [this] { undo(); });
    bind(QKeySequence::Redo, [this] { redo(); });
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), [this] { redo(); });
    bind(QKeySequence(Qt::Key_T), [this] { terrainView->setSculptMode(!terrainView->isSculpting()); });
    bind(QKeySequence(Qt::Key_P), [this] { playButton->click(); });
    bind(QKeySequence(Qt::Key_BracketLeft), [this] { brushSlider->setValue(brushSlider->value() - 2); });
    bind(QKeySequence(Qt::Key_BracketRight), [this] { brushSlider->setValue(brushSlider->value() + 2); });
    bind(QKeySequence(Qt::Key_G), [this] { onGenerateTerrain(); });
    bind(QKeySequence(Qt::Key_N), [this] { onNewSeed(); });
    bind(QKeySequence(Qt::Key_F), [this] { terrainView->setWalkMode(!terrainView->isWalking()); });

    const terrain::BrushType order[] = {
        terrain::BrushType::Ridge,  terrain::BrushType::Valley,  terrain::BrushType::Plateau, terrain::BrushType::Water,
        terrain::BrushType::Eraser, terrain::BrushType::Flowers, terrain::BrushType::Sheep,   terrain::BrushType::Deer};
    for (int i = 0; i < static_cast<int>(std::size(order)); ++i) {
        const int id = static_cast<int>(order[i]);
        bind(QKeySequence(Qt::Key_1 + i), [this, id] { selectBrush(id); });
    }
}

void MainWindow::onBrushSizeChanged(int size) {
    paintWidget->setBrushSize(size);
    terrainView->setSculptRadius(size * kSculptRadiusPerBrushPx);
    brushLabel->setText(QString::number(size) + "px");
}

void MainWindow::onErosionChanged(int value) {
    erosionLabel->setText(QString::number(value / static_cast<double>(ui::kErosionSteps), 'f', 1) + "x");
}

void MainWindow::onDecorChanged() {
    if (lastHeights.size() == 0) return; // shown once the first terrain is generated
    const terrain::DecorRequest request = paintWidget->decorations(static_cast<int>(lastHeights.rows()));
    terrainView->setDecorations(terrain::placeDecorations(lastHeights, lastSeaLevel, request, seed));
}

void MainWindow::onNewSeed() {
    seed = QRandomGenerator::global()->bounded(1u, 1000000u);
    updateSeedLabel();
    onSketchChanged();
}

void MainWindow::updateSeedLabel() { seedLabel->setText(QString("Seed: %1").arg(seed)); }

void MainWindow::onSketchChanged() {
    if (livePreviewBox->isChecked()) liveTimer->start(); // restarts the debounce window
}

void MainWindow::onGenerateTerrain() {
    if (worker) { // coalesce: run once more after the current generation
        regenerateQueued = true;
        return;
    }
    if (paintWidget->isEmpty()) {
        statusLabel->setText("Draw at least one stroke (e.g. a ridge)");
        return;
    }
    const unsigned int usedSeed = seed;
    runGeneration(ui::kTerrainSize, {}, [this, usedSeed](const Eigen::MatrixXd& heights, double seaLevel) {
        baseHeights = heights;
        lastSeaLevel = seaLevel;
        showTerrain();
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
        this, "Export resolution", "Heightmap size in cells (Unity prefers 2^n + 1; larger takes longer):", sizes, 1,
        false, &ok);
    if (!ok) return;

    auto writer = [path, offset = sculptOffset](const Eigen::MatrixXd& heights) {
        exportTerrain(path, terrain::withSculpt(heights, offset));
    };
    runGeneration(choice.toInt(), writer, [this, path](const Eigen::MatrixXd&, double) {
        statusLabel->setText("Exported " + QFileInfo(path).fileName());
    });
}

void MainWindow::runGeneration(int size, const WorkerStep& inWorker, const DoneCallback& onDone) {
    terrain::LayeredParams params;
    params.seed = seed;
    params.erosionDensity = erosionSlider->value() / static_cast<double>(ui::kErosionSteps);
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
            QMetaObject::invokeMethod(
                this, [this, fraction]() { progressBar->setValue(static_cast<int>(fraction * 100)); },
                Qt::QueuedConnection);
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

// --- Sculpting -----------------------------------------------------------------

void MainWindow::showTerrain() {
    lastHeights = terrain::withSculpt(baseHeights, sculptOffset);
    if (simulation)
        simulation->setRock(lastHeights); // materials stay; the next frame shows it
    else
        terrainView->setTerrain(lastHeights, lastSeaLevel);
}

void MainWindow::beginSculptStroke() {
    if (materialBrushActive) return; // pouring is not a sculpt stroke
    sculptUndo.push_back(sculptOffset);
    if (sculptUndo.size() > kSculptHistory) sculptUndo.erase(sculptUndo.begin());
    sculptRedo.clear();
    updateHistoryButtons();
}

void MainWindow::onSculptDab(const terrain::SculptDab& dab) {
    if (lastHeights.size() == 0) return;
    lastHeights = terrain::applySculptDab(lastHeights, dab);
    sculptOffset = lastHeights - baseHeights; // same size: both come from the preview
    if (simulation)
        simulation->sculpt(dab);
    else
        terrainView->setTerrain(lastHeights, lastSeaLevel);
}

// --- Material sandbox ----------------------------------------------------------

bool MainWindow::ensureSimulation() {
    if (simulation) return true;
    if (lastHeights.size() == 0) return false;
    simulation = std::make_unique<terrain::MaterialSimulation>(lastHeights);
    simulation->setWind(wind);
    simulation->setRunning(true);
    playButton->setChecked(true);
    shownFrame = 0;
    shownExplosions = 0;
    shownFailures = 0;
    simulationTimer->start();
    return true;
}

void MainWindow::stopSimulation() {
    if (!simulation) return;
    simulationTimer->stop();
    simulation.reset();
    playButton->setChecked(false);
    terrainView->clearMaterialLayers();
    terrainView->setTerrain(lastHeights, lastSeaLevel);
}

void MainWindow::onMaterialDab(terrain::Material material, double row, double col, double radius, bool remove) {
    if (!ensureSimulation()) return;
    const bool cover = material == terrain::Material::Vegetation || material == terrain::Material::Fire;
    const float amount = cover ? kCoverPerDab : (remove ? kRemovePerDab : kPourPerDab);
    simulation->addMaterial(material, row, col, radius, remove ? -amount : amount);
}

void MainWindow::showSimulationFrame() {
    if (!simulation) return;
    const auto frame = simulation->latest();
    if (frame->frame == shownFrame) return;
    shownFrame = frame->frame;
    terrainView->setTerrain(frame->surface, lastSeaLevel);
    terrainView->setMaterialLayers(*frame);
    if (frame->explosions > shownExplosions) {
        statusLabel->setText(frame->explosions - shownExplosions > 1 ? "Steam explosions! Lava met too much water"
                                                                     : "Steam explosion! Lava met too much water");
        shownExplosions = frame->explosions;
    }
    if (frame->failures > shownFailures) {
        shownFailures = frame->failures;
        qWarning("Simulation error: %s", frame->error.c_str());
        statusLabel->setText("Simulation skipped an action: " + QString::fromStdString(frame->error));
    }
    if (!simulation->isRunning()) playButton->setChecked(false); // paused itself after a failed step
}

void MainWindow::onWindChanged() {
    const float strength = windSlider->value() / static_cast<float>(ui::kWindSteps);
    const terrain::WindVector w = terrain::windFromDial(windDial->value(), strength, ui::kMaxWind);
    wind = w.grid;
    terrainView->setWindIndicator(QVector2D(w.world.x(), w.world.y()), strength);
    if (simulation) simulation->setWind(wind);
}

void MainWindow::selectMaterial(terrain::Material material) {
    materialBrushActive = true;
    terrainView->setMaterialBrush(material);
}

void MainWindow::undo() {
    if (!terrainView->isSculpting()) {
        paintWidget->undo();
        return;
    }
    if (sculptUndo.empty()) return;
    sculptRedo.push_back(sculptOffset);
    sculptOffset = sculptUndo.back();
    sculptUndo.pop_back();
    showTerrain();
    onDecorChanged();
    updateHistoryButtons();
}

void MainWindow::redo() {
    if (!terrainView->isSculpting()) {
        paintWidget->redo();
        return;
    }
    if (sculptRedo.empty()) return;
    sculptUndo.push_back(sculptOffset);
    sculptOffset = sculptRedo.back();
    sculptRedo.pop_back();
    showTerrain();
    onDecorChanged();
    updateHistoryButtons();
}

void MainWindow::updateHistoryButtons() {
    const bool sculpting = terrainView->isSculpting();
    undoButton->setEnabled(sculpting ? !sculptUndo.empty() : paintWidget->canUndo());
    redoButton->setEnabled(sculpting ? !sculptRedo.empty() : paintWidget->canRedo());
}

void MainWindow::selectSculptTool(terrain::SculptTool tool) {
    if (QAbstractButton* button = sculptGroup->button(static_cast<int>(tool))) button->setChecked(true);
    materialBrushActive = false;
    terrainView->setMaterialBrush(std::nullopt);
    terrainView->setSculptTool(tool);
}
